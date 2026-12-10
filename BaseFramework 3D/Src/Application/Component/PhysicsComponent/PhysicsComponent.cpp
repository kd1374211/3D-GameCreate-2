#include "PhysicsComponent.h"

// フレームワーク
#include "../../../Framework/Direct3D/KdGLTFLoader.h"

// 定数
#include "../../Const/PhysicsMaterialConsts.h"

// マネージャー
#include "../../Physics/PhysicsManager.h"
#include "../../Physics/PhysicsWorld.h"

// ============================================================
// 内部ヘルパー
// ============================================================
namespace
{
	// 頂点の座標一致判定用（0.0001m = 0.1mm 単位に丸めた座標）
	struct QuantizedPos
	{
		int64_t x, y, z;
		bool operator==(const QuantizedPos& o) const { return x == o.x && y == o.y && z == o.z; }
	};

	struct QuantizedPosHash
	{
		size_t operator()(const QuantizedPos& p) const
		{
			size_t h = std::hash<int64_t>()(p.x);
			h ^= std::hash<int64_t>()(p.y) + 0x9e3779b9 + (h << 6) + (h >> 2);
			h ^= std::hash<int64_t>()(p.z) + 0x9e3779b9 + (h << 6) + (h >> 2);
			return h;
		}
	};

	// 指定されたワールド（未指定時はメインワールド）の BodyInterface を返す
	JPH::BodyInterface& BodyIF(PhysicsWorld* world = nullptr)
	{
		return world ? world->GetBodyInterface() : PHYSICSMGR.GetBodyInterface();
	}

	// ---------- ボディ生成 ----------

	// 共通設定でボディを作成して世界に追加する。
	// isTerrain が true のときだけ、内部エッジ除去とスリープ設定も反映する
	JPH::BodyID CreateBody(const JPH::ShapeRefC& shape, const PhysicsInitData& initData, bool isTerrain)
	{
		JPH::BodyCreationSettings settings(
			shape,
			JPH::RVec3(initData.pos.x, initData.pos.y, initData.pos.z),
			JPH::Quat(initData.rot.x, initData.rot.y, initData.rot.z, initData.rot.w),
			initData.motionType,
			initData.layer
		);

		settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
		settings.mMassPropertiesOverride.mMass = initData.mass;
		settings.mMotionQuality = initData.motionQuality;
		settings.mUserData = initData.userData;
		settings.mIsSensor = initData.isSensor;
		settings.mFriction = initData.friction;
		settings.mRestitution = initData.restitution;
		settings.mLinearDamping = initData.linearDamping;
		settings.mAngularDamping = initData.angularDamping;

		if (isTerrain)
		{
			settings.mEnhancedInternalEdgeRemoval = true;
			settings.mAllowSleeping = initData.allowSleeping;
		}

		const JPH::EActivation activation = initData.isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate;
		auto& bodyInterface = BodyIF();

		// ID の指定があれば、その ID で作る（毎回同じ ID になり、接触を解く順番がそろう）
		if (!initData.bodyID.IsInvalid())
		{
			if (bodyInterface.CreateBodyWithID(initData.bodyID, settings))
			{
				bodyInterface.AddBody(initData.bodyID, activation);
				return initData.bodyID;
			}

			// 既に使われている ID なら、自動の ID で作る（ボディが無くなるのを防ぐ）
			KdDebugGUI::Instance().AddLog(LogSheet::System, "CreateBodyWithID failed: BodyID %u is already in use\n", initData.bodyID.GetIndexAndSequenceNumber());
		}

		return bodyInterface.CreateAndAddBody(settings, activation);
	}

	// ---------- 形状の後加工 ----------

	// 拡縮が単位でなければ ScaledShape を適用する。失敗時は false
	bool ApplyScale(JPH::ShapeRefC& shape, const Math::Vector3& scale)
	{
		const JPH::Vec3 jphScale(scale.x, scale.y, scale.z);
		if (jphScale == JPH::Vec3::sReplicate(1.0f)) return true;

		JPH::ScaledShapeSettings settings(shape, jphScale);
		const auto result = settings.Create();
		if (result.HasError()) return false;

		shape = result.Get();
		return true;
	}

	// 回転軸オフセット（OffsetCenterOfMassShape）を適用する。失敗時は元の形状のまま
	void ApplyPivotOffset(JPH::ShapeRefC& shape, const Math::Vector3& offset)
	{
		const JPH::Vec3 jphOffset(offset.x, offset.y, offset.z);
		if (jphOffset == JPH::Vec3::sZero()) return;

		JPH::OffsetCenterOfMassShapeSettings settings(jphOffset, shape);
		const auto result = settings.Create();
		if (!result.HasError())
		{
			shape = result.Get();
		}
	}

	// ---------- モデルの形状生成 ----------

	// メッシュシェイプを作成する。失敗時は nullptr
	JPH::ShapeRefC CreateMeshShape(const JPH::VertexList& vertices, const JPH::IndexedTriangleList& triangles,
		const JPH::PhysicsMaterialList& materials, float activeEdgeAngleDeg)
	{
		// アクティブエッジ（Ghost Collision対策）：隣り合うポリゴンの角度差が小さい継ぎ目を
		// 障害物として判定しないよう、法線を滑らかに補正する
		JPH::MeshShapeSettings settings(vertices, triangles, materials);
		settings.mActiveEdgeCosThresholdAngle = cosf(JPH::DegreesToRadians(activeEdgeAngleDeg));

		const auto result = settings.Create();
		if (result.HasError()) return nullptr;
		return result.Get();
	}

	// Dynamic 用：ノードごとの凸包を CompoundShape にまとめる。
	// 凸包が1つも作れなかった場合は、全頂点の凸包にフォールバックする。失敗時は nullptr
	JPH::ShapeRefC BuildDynamicModelShape(const KdGLTFModel& model, const std::vector<Math::Vector3>& allVertices)
	{
		JPH::StaticCompoundShapeSettings compoundSettings;

		for (const auto& node : model.Nodes)
		{
			if (!node.IsMesh || node.Mesh.Vertices.size() < 4) continue;

			// ノードごとの頂点リストを抽出
			std::vector<JPH::Vec3> nodeVertices;
			nodeVertices.reserve(node.Mesh.Vertices.size());
			for (const auto& v : node.Mesh.Vertices)
			{
				nodeVertices.push_back(JPH::Vec3(v.Pos.x, v.Pos.y, v.Pos.z));
			}

			// パーツ単位で凸包を作成し、オフセットなしでサブシェイプとして追加
			JPH::ConvexHullShapeSettings convexSettings(nodeVertices.data(), static_cast<int>(nodeVertices.size()));
			const JPH::Shape::ShapeResult subShapeResult = convexSettings.Create();
			if (subShapeResult.IsValid())
			{
				compoundSettings.AddShape(JPH::Vec3::sZero(), JPH::Quat::sIdentity(), subShapeResult.Get());
			}
		}

		// フォールバック：全体を1つの凸包にする
		if (compoundSettings.mSubShapes.empty())
		{
			std::vector<JPH::Vec3> convexVertices;
			convexVertices.reserve(allVertices.size());
			for (const auto& v : allVertices)
			{
				convexVertices.push_back(JPH::Vec3(v.x, v.y, v.z));
			}

			JPH::ConvexHullShapeSettings convexSettings(convexVertices.data(), static_cast<int>(convexVertices.size()));
			const auto convexResult = convexSettings.Create();
			if (convexResult.HasError()) return nullptr;
			return convexResult.Get();
		}

		const JPH::Shape::ShapeResult result = compoundSettings.Create();
		if (result.HasError()) return nullptr;
		return result.Get();
	}

	// ---------- ジオメトリ収集 ----------

	// 全メッシュノードの頂点とインデックスを集める（マテリアル無し・Faces の順）
	void CollectModelGeometry(const KdGLTFModel& model, std::vector<Math::Vector3>& outVertices, std::vector<unsigned int>& outIndices)
	{
		for (const auto& node : model.Nodes)
		{
			if (!node.IsMesh) continue;
			const auto& mesh = node.Mesh;
			const unsigned int vertexOffset = static_cast<unsigned int>(outVertices.size());

			for (const auto& vertex : mesh.Vertices)
			{
				outVertices.push_back(vertex.Pos);
			}
			for (const auto& face : mesh.Faces)
			{
				outIndices.push_back(vertexOffset + face.Idx[0]);
				outIndices.push_back(vertexOffset + face.Idx[1]);
				outIndices.push_back(vertexOffset + face.Idx[2]);
			}
		}
	}

	// 地形用：頂点とインデックスに加えて、三角形ごとのマテリアル番号も集める（Subsets の順）
	void CollectTerrainGeometry(const KdGLTFModel& model, const std::vector<uint32_t>& matMap,
		std::vector<Math::Vector3>& outVertices, std::vector<unsigned int>& outIndices, std::vector<uint32_t>& outTriMaterials)
	{
		for (const auto& node : model.Nodes)
		{
			if (!node.IsMesh) continue;
			const auto& mesh = node.Mesh;
			const unsigned int vertexOffset = static_cast<unsigned int>(outVertices.size());

			// 頂点データの集約
			for (const auto& vertex : mesh.Vertices)
			{
				outVertices.push_back(vertex.Pos);
			}

			// Subsets（マテリアルごとの面グループ）を巡回
			for (const auto& subset : mesh.Subsets)
			{
				const int matIndex = subset.MaterialNo;

				uint32_t jphMatIdx = 0;
				if (matIndex >= 0 && matIndex < static_cast<int>(matMap.size()))
				{
					jphMatIdx = matMap[matIndex];
				}

				for (unsigned int f = 0; f < subset.FaceCount; ++f)
				{
					const unsigned int faceIndex = subset.FaceStart + f;
					if (faceIndex >= mesh.Faces.size()) break;

					const auto& face = mesh.Faces[faceIndex];

					outIndices.push_back(vertexOffset + face.Idx[0]);
					outIndices.push_back(vertexOffset + face.Idx[1]);
					outIndices.push_back(vertexOffset + face.Idx[2]);

					outTriMaterials.push_back(jphMatIdx);
				}
			}
		}
	}

	// ---------- 地形マテリアル ----------

	// 地形マテリアルの種類ぶんの Jolt マテリアルを作成する
	JPH::PhysicsMaterialList CreateTerrainMaterials()
	{
		JPH::PhysicsMaterialList materials;

		for (size_t matType = 0; matType < (size_t)ModelMaterialType::Number; matType++)
		{
			JPH::RefConst<JPH::PhysicsMaterial> material = new TerrainPhysicsMaterial(
				PhysicMaterialName[matType],
				JPH::Color::sGreen,
				MatPhysicsConst::Restitution[matType],
				MatPhysicsConst::Friction[matType],
				MatPhysicsConst::RollingResistance[matType]
			);
			materials.push_back(material);
		}

		return materials;
	}

	// モデルのマテリアル番号 → Jolt マテリアル番号の変換テーブルを作る（名前のキーワード一致、見つからなければ0）
	std::vector<uint32_t> BuildMaterialMap(const KdGLTFModel& model)
	{
		std::vector<uint32_t> matMap(model.Materials.size(), 0);

		for (size_t i = 0; i < model.Materials.size(); ++i)
		{
			std::string matName = model.Materials[i].Name;
			std::transform(matName.begin(), matName.end(), matName.begin(), ::tolower);

			for (size_t matType = 0; matType < (size_t)ModelMaterialType::Number; matType++)
			{
				if (matName.find(PhysicMaterialKeyWord[matType]) != std::string::npos)
				{
					matMap[i] = static_cast<uint32_t>(matType);
					break;
				}
			}
		}

		return matMap;
	}

	// ---------- メッシュ構築 ----------

	// そのままの頂点・インデックスから Jolt のメッシュデータを作る
	void BuildRawMesh(const std::vector<Math::Vector3>& vertices, const std::vector<unsigned int>& indices,
		JPH::VertexList& outVertices, JPH::IndexedTriangleList& outTriangles)
	{
		outVertices.reserve(vertices.size());
		for (const auto& v : vertices)
		{
			outVertices.push_back(JPH::Float3(v.x, v.y, v.z));
		}

		outTriangles.reserve(indices.size() / 3);
		for (size_t i = 0; i < indices.size(); i += 3)
		{
			outTriangles.push_back(JPH::IndexedTriangle(indices[i], indices[i + 1], indices[i + 2]));
		}
	}

	// 座標が一致する頂点を1つのインデックスに統合し、潰れた三角形を除外して Jolt のメッシュデータを作る
	// （mEnhancedInternalEdgeRemoval を正しく機能させるため）
	void BuildWeldedMesh(const std::vector<Math::Vector3>& vertices, const std::vector<unsigned int>& indices,
		const std::vector<uint32_t>& triMaterials, JPH::VertexList& outVertices, JPH::IndexedTriangleList& outTriangles)
	{
		outVertices.reserve(vertices.size());
		outTriangles.reserve(indices.size() / 3);

		std::unordered_map<QuantizedPos, uint32_t, QuantizedPosHash> vertexWeldMap;
		vertexWeldMap.reserve(vertices.size());

		auto getWeldedIndex = [&](const Math::Vector3& pos) -> uint32_t
			{
				// 0.0001m (0.1mm) 単位で丸めて同一座標を判定
				const QuantizedPos key{
					static_cast<int64_t>(std::llround(pos.x * 10000.0)),
					static_cast<int64_t>(std::llround(pos.y * 10000.0)),
					static_cast<int64_t>(std::llround(pos.z * 10000.0))
				};

				const auto it = vertexWeldMap.find(key);
				if (it != vertexWeldMap.end())
				{
					return it->second;
				}

				const uint32_t newIdx = static_cast<uint32_t>(outVertices.size());
				outVertices.push_back(JPH::Float3(pos.x, pos.y, pos.z));
				vertexWeldMap.emplace(key, newIdx);
				return newIdx;
			};

		for (size_t i = 0; i < indices.size(); i += 3)
		{
			const Math::Vector3& p0 = vertices[indices[i]];
			const Math::Vector3& p1 = vertices[indices[i + 1]];
			const Math::Vector3& p2 = vertices[indices[i + 2]];

			const uint32_t idx0 = getWeldedIndex(p0);
			const uint32_t idx1 = getWeldedIndex(p1);
			const uint32_t idx2 = getWeldedIndex(p2);

			// 1. 同一インデックスの重複チェック
			if (idx0 == idx1 || idx1 == idx2 || idx2 == idx0) continue;

			// 2. 3頂点から面積（外積の長さの2乗）を計算し、潰れた三角形を除外
			const JPH::Vec3 v0(p0.x, p0.y, p0.z);
			const JPH::Vec3 v1(p1.x, p1.y, p1.z);
			const JPH::Vec3 v2(p2.x, p2.y, p2.z);

			const JPH::Vec3 cross = (v1 - v0).Cross(v2 - v0);
			if (cross.LengthSq() < 1.0e-8f) continue;

			const uint32_t triIdx = static_cast<uint32_t>(i / 3);
			const uint32_t matIdx = (triIdx < triMaterials.size()) ? triMaterials[triIdx] : 0;

			outTriangles.push_back(JPH::IndexedTriangle(idx0, idx1, idx2, matIdx));
		}
	}
}

// ============================================================
// 初期化（形状別）
// ============================================================

bool PhysicsComponent::InitTerrainModel(const std::string& path, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;

	const std::shared_ptr<KdGLTFModel> spModel = KdLoadGLTFModel(path);
	if (!spModel) return false;

	// 1. メッシュと面（Subsets）の収集
	const std::vector<uint32_t> matMap = BuildMaterialMap(*spModel);

	std::vector<Math::Vector3> allVertices;
	std::vector<unsigned int>  allIndices;
	std::vector<uint32_t>      triangleMaterials;
	CollectTerrainGeometry(*spModel, matMap, allVertices, allIndices, triangleMaterials);

	if (allVertices.empty() || allIndices.empty()) return false;

	// 2. 形状の生成
	JPH::ShapeRefC finalShape;
	if (initData.motionType != JPH::EMotionType::Dynamic)
	{
		// 静的：重複頂点を統合したメッシュシェイプ
		JPH::VertexList jphVertices;
		JPH::IndexedTriangleList jphTriangles;
		BuildWeldedMesh(allVertices, allIndices, triangleMaterials, jphVertices, jphTriangles);

		// 有効な三角形が1つも残らなかった場合は失敗とする
		if (jphTriangles.empty()) return false;

		finalShape = CreateMeshShape(jphVertices, jphTriangles, CreateTerrainMaterials(), 60.0f);
	}
	else
	{
		// 動的：凸包の CompoundShape
		finalShape = BuildDynamicModelShape(*spModel, allVertices);
	}
	if (!finalShape) return false;

	// 3. 拡縮・回転軸オフセット
	if (!ApplyScale(finalShape, initData.scale)) return false;
	ApplyPivotOffset(finalShape, initData.rotPivotOffset);

	// 4. Body の作成・追加
	m_bodyID = CreateBody(finalShape, initData, true);

	return true;
}

bool PhysicsComponent::Init(const std::string& path, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;

	const std::shared_ptr<KdGLTFModel> spModel = KdLoadGLTFModel(path);
	if (!spModel) return false;

	// 1. メッシュの収集
	std::vector<Math::Vector3> allVertices;
	std::vector<unsigned int>  allIndices;
	CollectModelGeometry(*spModel, allVertices, allIndices);

	if (allVertices.empty() || allIndices.empty()) return false;

	// 2. 形状の生成
	JPH::ShapeRefC finalShape;
	if (initData.motionType != JPH::EMotionType::Dynamic)
	{
		// 静的：メッシュシェイプ
		JPH::VertexList jphVertices;
		JPH::IndexedTriangleList jphTriangles;
		BuildRawMesh(allVertices, allIndices, jphVertices, jphTriangles);

		finalShape = CreateMeshShape(jphVertices, jphTriangles, JPH::PhysicsMaterialList(), 50.0f);
	}
	else
	{
		// 動的：凸包の CompoundShape
		finalShape = BuildDynamicModelShape(*spModel, allVertices);
	}
	if (!finalShape) return false;

	// 3. 拡縮
	if (!ApplyScale(finalShape, initData.scale)) return false;

	// 4. Body の作成・追加
	m_bodyID = CreateBody(finalShape, initData, false);

	return true;
}

void PhysicsComponent::Init(float radius, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;

	JPH::SphereShapeSettings sphereSettings(radius);
	const auto shapeResult = sphereSettings.Create();
	if (shapeResult.HasError()) return;	// 形状を作れなければボディは無効のまま

	m_bodyID = CreateBody(shapeResult.Get(), initData, false);
}

void PhysicsComponent::Init(const Math::Vector3& halfExtents, const PhysicsInitData& initData)
{
	m_isStatic = initData.isStatic;

	JPH::BoxShapeSettings boxSettings(JPH::Vec3(halfExtents.x, halfExtents.y, halfExtents.z));
	const auto shapeResult = boxSettings.Create();
	if (shapeResult.HasError()) return;	// 形状を作れなければボディは無効のまま

	m_bodyID = CreateBody(shapeResult.Get(), initData, false);
}

// メインワールドのボディを BodyID 維持のまま指定ワールドへ複製する初期化
bool PhysicsComponent::InitCopyFromMainWorld(const JPH::BodyID& srcBodyID, PhysicsWorld* targetWorld, uint64_t userData, bool forceStatic)
{
	if (srcBodyID.IsInvalid() || !targetWorld) return false;

	m_pWorld = targetWorld;
	m_isSimulation = true;

	// メインワールドから読み取りロックで全パラメータを取得
	JPH::BodyLockRead lock(PHYSICSMGR.GetSystem().GetBodyLockInterface(), srcBodyID);
	if (!lock.Succeeded()) return false;

	const JPH::Body& srcBody = lock.GetBody();
	const JPH::EMotionType motionType = forceStatic ? JPH::EMotionType::Static : srcBody.GetMotionType();
	m_isStatic = (motionType == JPH::EMotionType::Static);

	// OffsetCenterOfMassShape 適用時でもワールド座標・回転軸が完全一致するよう姿勢を取得
	const JPH::RVec3 srcPos = srcBody.GetPosition();
	const JPH::Quat srcRot = srcBody.GetRotation();

	JPH::BodyCreationSettings settings(
		srcBody.GetShape(),
		srcPos,
		srcRot,
		motionType,
		srcBody.GetObjectLayer()
	);

	settings.mFriction = srcBody.GetFriction();
	settings.mRestitution = srcBody.GetRestitution();
	settings.mIsSensor = srcBody.IsSensor();
	settings.mEnhancedInternalEdgeRemoval = srcBody.GetEnhancedInternalEdgeRemoval();
	settings.mUserData = userData;

	// 動的・キネマティックボディの場合は質量・減衰・モーションクオリティ・現在速度を引き継ぐ
	if (!srcBody.IsStatic())
	{
		if (const auto* motionProps = srcBody.GetMotionProperties())
		{
			settings.mMotionQuality = motionProps->GetMotionQuality();
			settings.mAllowSleeping = motionProps->GetAllowSleeping();
			settings.mLinearDamping = motionProps->GetLinearDamping();
			settings.mAngularDamping = motionProps->GetAngularDamping();

			if (srcBody.IsDynamic())
			{
				const float invMass = motionProps->GetInverseMass();
				if (invMass > 0.0f)
				{
					settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
					settings.mMassPropertiesOverride.mMass = 1.0f / invMass;
				}
			}
			else if (!m_isStatic)
			{
				settings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
				settings.mMassPropertiesOverride.mMass = 1.0f;
			}

			if (!forceStatic)
			{
				settings.mLinearVelocity = motionProps->GetLinearVelocity();
				settings.mAngularVelocity = motionProps->GetAngularVelocity();
			}
		}
	}

	// メインワールドとまったく同じ BodyID を指定して生成
	JPH::BodyInterface& dstBI = targetWorld->GetBodyInterface();
	JPH::Body* newBody = dstBI.CreateBodyWithID(srcBodyID, settings);
	if (!newBody) return false;

	const JPH::EActivation activation = (!m_isStatic && srcBody.IsActive())
		? JPH::EActivation::Activate
		: JPH::EActivation::DontActivate;
	dstBI.AddBody(srcBodyID, activation);

	m_bodyID = srcBodyID;
	return true;
}

// ============================================================
// ステータスの設定
// ============================================================

void PhysicsComponent::SetFriction(float friction)
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).SetFriction(m_bodyID, friction);
}

void PhysicsComponent::SetRestitution(float restitution)
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).SetRestitution(m_bodyID, restitution);
}

void PhysicsComponent::SetDamping(float linearDamp, float angularDamp)
{
	// 動かないものには設定しない
	if (m_isStatic || !IsBodyValid()) return;

	// 所属ワールドの PhysicsSystem から BodyLockInterface を取得
	JPH::BodyLockWrite lock(GetTargetWorld().GetSystem().GetBodyLockInterface(), m_bodyID);
	if (!lock.Succeeded()) return;

	// 静的ボディ以外なら MotionProperties を取得して変更できる
	if (auto* motionProps = lock.GetBody().GetMotionProperties())
	{
		motionProps->SetLinearDamping(linearDamp);
		motionProps->SetAngularDamping(angularDamp);
	}
}

// ============================================================
// 位置・回転・速度の操作
// ============================================================

void PhysicsComponent::SetPosition(const JPH::RVec3& pos)
{
	if (!IsBodyValid()) return;

	// 座標だけを書き換える（休止状態のボディは起こさない）
	BodyIF(m_pWorld).SetPosition(m_bodyID, pos, JPH::EActivation::DontActivate);
}

void PhysicsComponent::SetRotation(const JPH::Quat& rotation)
{
	if (!IsBodyValid()) return;

	// 回転だけを書き換える（休止状態のボディは起こさない）
	BodyIF(m_pWorld).SetRotation(m_bodyID, rotation, JPH::EActivation::DontActivate);
}

void PhysicsComponent::SetPositionAndRotation(const JPH::RVec3& pos, const JPH::Quat& rotation)
{
	if (!IsBodyValid()) return;

	// 座標と回転だけを書き換える（休止状態のボディは起こさない）
	BodyIF(m_pWorld).SetPositionAndRotation(m_bodyID, pos, rotation, JPH::EActivation::DontActivate);
}

void PhysicsComponent::SetLinearVelocity(const JPH::Vec3& newVel)
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).SetLinearVelocity(m_bodyID, newVel);
}

void PhysicsComponent::SetAngularVelocity(const JPH::Vec3& newVel)
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).SetAngularVelocity(m_bodyID, newVel);
}

void PhysicsComponent::AddImpulse(const JPH::Vec3& inForce)
{
	if (!IsBodyValid() || m_isStatic) return;

	BodyIF(m_pWorld).AddImpulse(m_bodyID, inForce);
}

// ============================================================
// Jolt世界の操作
// ============================================================

void PhysicsComponent::ActivateBody()
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).ActivateBody(m_bodyID);
}

void PhysicsComponent::DeactivateBody()
{
	if (!IsBodyValid()) return;

	BodyIF(m_pWorld).DeactivateBody(m_bodyID);
}

bool PhysicsComponent::IsActive() const
{
	return IsBodyValid() && BodyIF(m_pWorld).IsActive(m_bodyID);
}

void PhysicsComponent::RemoveBody() const
{
	// BodyIDが有効で、世界に存在しているときだけ取り除く
	if (!IsBodyValid()) return;

	auto& bodyInterface = BodyIF(m_pWorld);
	if (bodyInterface.IsAdded(m_bodyID))
	{
		bodyInterface.RemoveBody(m_bodyID);
	}
}

void PhysicsComponent::AddBody() const
{
	// BodyIDが有効で、世界に存在していないときだけ追加する
	if (!IsBodyValid()) return;

	auto& bodyInterface = BodyIF(m_pWorld);
	if (!bodyInterface.IsAdded(m_bodyID))
	{
		bodyInterface.AddBody(m_bodyID, m_isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
	}
}

// ============================================================
// 同期
// ============================================================

void PhysicsComponent::Sync(Math::Vector3& outPos, Math::Quaternion& outRot)
{
	// 静的なものは同期不要
	if (m_isStatic || !IsBodyValid()) return;

	auto& bodyInterface = BodyIF(m_pWorld);
	if (!bodyInterface.IsAdded(m_bodyID)) return;

	// Joltから値を取得して、呼び出し元の変数に格納
	const JPH::RVec3 pos = bodyInterface.GetPosition(m_bodyID);
	const JPH::Quat rot = bodyInterface.GetRotation(m_bodyID);

	outPos = Math::Vector3(pos.GetX(), pos.GetY(), pos.GetZ());
	outRot = Math::Quaternion(rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW());
}

// ============================================================
// ゲッター
// ============================================================

float PhysicsComponent::GetMass() const
{
	constexpr float kDefaultMass = 1.0f;

	if (m_isStatic || !IsBodyValid()) return kDefaultMass;

	JPH::BodyLockRead lock(GetTargetWorld().GetSystem().GetBodyLockInterface(), m_bodyID);
	if (lock.Succeeded() && lock.GetBody().IsDynamic())
	{
		// Dynamic ボディの場合は MotionProperties から逆質量を取得
		if (const auto* motionProps = lock.GetBody().GetMotionProperties())
		{
			const float invMass = motionProps->GetInverseMass();
			if (invMass > 0.0f) return 1.0f / invMass;
		}
	}

	return kDefaultMass;
}

JPH::Vec3 PhysicsComponent::GetPosition() const
{
	if (!IsBodyValid()) return JPH::Vec3::sZero();

	return BodyIF(m_pWorld).GetPosition(m_bodyID);
}

JPH::Quat PhysicsComponent::GetRotation() const
{
	if (!IsBodyValid()) return JPH::Quat::sIdentity();

	return BodyIF(m_pWorld).GetRotation(m_bodyID);
}

JPH::Vec3 PhysicsComponent::GetLinearVelocity() const
{
	if (!IsBodyValid()) return JPH::Vec3::sZero();

	return BodyIF(m_pWorld).GetLinearVelocity(m_bodyID);
}

JPH::Vec3 PhysicsComponent::GetAngularVelocity() const
{
	if (!IsBodyValid()) return JPH::Vec3::sZero();

	return BodyIF(m_pWorld).GetAngularVelocity(m_bodyID);
}

// ============================================================
// 破棄
// ============================================================

void PhysicsComponent::Release()
{
	if (!IsBodyValid()) return;

	auto& bodyInterface = BodyIF(m_pWorld);

	// 世界に存在していたら削除する
	if (bodyInterface.IsAdded(m_bodyID))
	{
		bodyInterface.RemoveBody(m_bodyID);

		// DEBUG
		// ログに追加
		if (!m_isSimulation) KdDebugGUI::Instance().AddLog(LogSheet::System, "BodyID %u is removed from the world\n", m_bodyID.GetIndexAndSequenceNumber());
	}

	// メモリを解放して、IDを無効化する
	bodyInterface.DestroyBody(m_bodyID);
	m_bodyID = JPH::BodyID();
}

// 操作対象の物理ワールドを取得するヘルパー
PhysicsWorld& PhysicsComponent::GetTargetWorld() const
{
	return m_pWorld ? *m_pWorld : PHYSICSMGR.GetMainWorld();
}

void PhysicsComponent::AddLogBodyID(const std::string& name) const
{
	if (!IsBodyValid()) return;
	auto& bodyInterface = BodyIF(m_pWorld);
	if (bodyInterface.IsAdded(m_bodyID))
	{
		KdDebugGUI::Instance().AddLog(m_isSimulation ? LogSheet::Simulation : LogSheet::System, "BodyID %u (%s) is added to the world\n", m_bodyID.GetIndexAndSequenceNumber(), name.c_str());
	}
	else
	{
		KdDebugGUI::Instance().AddLog(m_isSimulation ? LogSheet::Simulation : LogSheet::System, "BodyID %u (%s) is NOT added to the world\n", m_bodyID.GetIndexAndSequenceNumber(), name.c_str());
	}
}