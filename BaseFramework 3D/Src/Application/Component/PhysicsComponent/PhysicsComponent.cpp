#include "PhysicsComponent.h"
#include "../../Physics/PhysicsManager.h"
#include "../../../Framework/Direct3D/KdGLTFLoader.h"
#include "../../Const/PhysicsMaterialConsts.h"

bool PhysicsComponent::InitTerrainModel(const std::string& path, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	std::shared_ptr<KdGLTFModel> spModel = KdLoadGLTFModel(path);
	if (!spModel) return false;

	// =========================================================
	// ステップ 1: initData から Jolt マテリアルを作成
	// =========================================================
	JPH::PhysicsMaterialList jphMaterials;
	JPH::RefConst<JPH::PhysicsMaterial> materialMat;

	for (size_t matType = 0; matType < (size_t)ModelMaterialType::Number; matType++)
	{
		materialMat = new TerrainPhysicsMaterial(
			PhysicMaterialName[matType],
			JPH::Color::sGreen,
			MatPhysicsConst::Restitution[matType],
			MatPhysicsConst::Friction[matType],
			MatPhysicsConst::RollingResistance[matType]
		);
		jphMaterials.push_back(materialMat);
	}

	// モデルのマテリアルインデックスから Jolt マテリアルIDへの変換テーブル
	std::vector<uint32_t> modelMatToJphMatMap(spModel->Materials.size());
	for (size_t i = 0; i < spModel->Materials.size(); ++i)
	{
		std::string matName = spModel->Materials[i].Name;
		std::transform(matName.begin(), matName.end(), matName.begin(), ::tolower);

		bool isMatFound = false;
		for (size_t matType = 0; matType < (size_t)ModelMaterialType::Number; matType++)
		{
			if (matName.find(PhysicMaterialKeyWord[matType]) != std::string::npos)
			{
				modelMatToJphMatMap[i] = static_cast<uint32_t>(matType);
				isMatFound = true;
				break;
			}
		}

		if (!isMatFound)
		{
			modelMatToJphMatMap[i] = 0;
		}
	}

	// =========================================================
	// ステップ 2: メッシュと面（Subsets）の構築（重複頂点マージ付き）
	// =========================================================
	std::vector<Math::Vector3> allVertices;
	std::vector<unsigned int>  allIndices;
	std::vector<uint32_t>      triangleMaterialIndices;

	for (const auto& node : spModel->Nodes)
	{
		if (!node.IsMesh) continue;
		const auto& mesh = node.Mesh;
		unsigned int vertexOffset = static_cast<unsigned int>(allVertices.size());

		// 1. 頂点データの集約
		for (const auto& vertex : mesh.Vertices)
		{
			allVertices.push_back(vertex.Pos);
		}

		// 2. Subsets（マテリアルごとの面グループ）を巡回
		for (const auto& subset : mesh.Subsets)
		{
			int matIndex = subset.MaterialNo;

			uint32_t jphMatIdx = 0;
			if (matIndex >= 0 && matIndex < static_cast<int>(modelMatToJphMatMap.size()))
			{
				jphMatIdx = modelMatToJphMatMap[matIndex];
			}

			for (unsigned int f = 0; f < subset.FaceCount; ++f)
			{
				unsigned int faceIndex = subset.FaceStart + f;
				if (faceIndex >= mesh.Faces.size()) break;

				const auto& face = mesh.Faces[faceIndex];

				allIndices.push_back(vertexOffset + face.Idx[0]);
				allIndices.push_back(vertexOffset + face.Idx[1]);
				allIndices.push_back(vertexOffset + face.Idx[2]);

				triangleMaterialIndices.push_back(jphMatIdx);
			}
		}
	}

	if (allVertices.empty() || allIndices.empty()) return false;

	// ★ 座標が一致する頂点を1つのインデックスに統合（mEnhancedInternalEdgeRemoval を正しく機能させるため）
	JPH::VertexList jphVertices;
	JPH::IndexedTriangleList jphTriangles;
	jphVertices.reserve(allVertices.size());
	jphTriangles.reserve(allIndices.size() / 3);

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

	std::unordered_map<QuantizedPos, uint32_t, QuantizedPosHash> vertexWeldMap;
	vertexWeldMap.reserve(allVertices.size());

	auto getWeldedIndex = [&](const Math::Vector3& pos) -> uint32_t
		{
			// 0.0001m (0.1mm) 単位で丸めて同一座標を判定
			QuantizedPos key{
				static_cast<int64_t>(std::llround(pos.x * 10000.0)),
				static_cast<int64_t>(std::llround(pos.y * 10000.0)),
				static_cast<int64_t>(std::llround(pos.z * 10000.0))
			};

			auto it = vertexWeldMap.find(key);
			if (it != vertexWeldMap.end())
			{
				return it->second;
			}

			uint32_t newIdx = static_cast<uint32_t>(jphVertices.size());
			jphVertices.push_back(JPH::Float3(pos.x, pos.y, pos.z));
			vertexWeldMap.emplace(key, newIdx);
			return newIdx;
		};

	for (size_t i = 0; i < allIndices.size(); i += 3)
	{
		const Math::Vector3& p0 = allVertices[allIndices[i]];
		const Math::Vector3& p1 = allVertices[allIndices[i + 1]];
		const Math::Vector3& p2 = allVertices[allIndices[i + 2]];

		uint32_t idx0 = getWeldedIndex(p0);
		uint32_t idx1 = getWeldedIndex(p1);
		uint32_t idx2 = getWeldedIndex(p2);

		// 1. 同一インデックスの重複チェック
		if (idx0 == idx1 || idx1 == idx2 || idx2 == idx0) continue;

		// 2. 3頂点から面積（外積の長さの2乗）を計算し、潰れた三角形を除外
		JPH::Vec3 v0(p0.x, p0.y, p0.z);
		JPH::Vec3 v1(p1.x, p1.y, p1.z);
		JPH::Vec3 v2(p2.x, p2.y, p2.z);

		JPH::Vec3 cross = (v1 - v0).Cross(v2 - v0);
		if (cross.LengthSq() < 1.0e-8f)
		{
			continue;
		}

		uint32_t triIdx = static_cast<uint32_t>(i / 3);
		uint32_t matIdx = (triIdx < triangleMaterialIndices.size()) ? triangleMaterialIndices[triIdx] : 0;

		jphTriangles.push_back(JPH::IndexedTriangle(
			idx0,
			idx1,
			idx2,
			matIdx
		));
	}

	JPH::ShapeRefC finalShape;
	if (initData.motionType != JPH::EMotionType::Dynamic)
	{
		// 有効な三角形が1つも残らなかった場合は失敗とする
		if (jphTriangles.empty()) return false;

		// メッシュシェイプの生成
		JPH::MeshShapeSettings meshSettings(jphVertices, jphTriangles, jphMaterials);
		meshSettings.mActiveEdgeCosThresholdAngle = cosf(JPH::DegreesToRadians(60.0f));

		auto result = meshSettings.Create();
		if (result.HasError()) return false;
		finalShape = result.Get();
	}
	else
	{
		// Dynamic 用 ConvexHull / CompoundShape
		JPH::StaticCompoundShapeSettings compoundSettings;

		for (const auto& node : spModel->Nodes)
		{
			if (!node.IsMesh || node.Mesh.Vertices.size() < 4) continue;

			std::vector<JPH::Vec3> nodeVertices;
			nodeVertices.reserve(node.Mesh.Vertices.size());
			for (const auto& v : node.Mesh.Vertices)
			{
				nodeVertices.push_back(JPH::Vec3(v.Pos.x, v.Pos.y, v.Pos.z));
			}

			JPH::ConvexHullShapeSettings convexSettings(nodeVertices.data(), static_cast<int>(nodeVertices.size()));
			JPH::Shape::ShapeResult subShapeResult = convexSettings.Create();

			if (subShapeResult.IsValid())
			{
				compoundSettings.AddShape(
					JPH::Vec3::sZero(),
					JPH::Quat::sIdentity(),
					subShapeResult.Get()
				);
			}
		}

		if (compoundSettings.mSubShapes.empty())
		{
			std::vector<JPH::Vec3> convexVertices;
			convexVertices.reserve(allVertices.size());
			for (const auto& v : allVertices)
			{
				convexVertices.push_back(JPH::Vec3(v.x, v.y, v.z));
			}
			JPH::ConvexHullShapeSettings convexSettings(convexVertices.data(), static_cast<int>(convexVertices.size()));
			auto convexResult = convexSettings.Create();
			if (convexResult.HasError()) return false;
			finalShape = convexResult.Get();
		}
		else
		{
			JPH::Shape::ShapeResult result = compoundSettings.Create();
			if (result.HasError()) return false;
			finalShape = result.Get();
		}
	}

	// =========================================================
	// ステップ 3: 拡大縮小（ScaledShape）の設定
	// =========================================================
	JPH::Vec3 jphScale(initData.scale.x, initData.scale.y, initData.scale.z);
	if (jphScale != JPH::Vec3::sReplicate(1.0f))
	{
		JPH::ScaledShapeSettings scaledSettings(finalShape, jphScale);
		auto scaledResult = scaledSettings.Create();
		if (scaledResult.HasError()) return false;

		finalShape = scaledResult.Get();
	}

	// =========================================================
	// ステップ 4: 回転軸オフセット（OffsetCenterOfMassShape）の設定
	// =========================================================
	JPH::Vec3 jphPivotOffset(initData.rotPivotOffset.x, initData.rotPivotOffset.y, initData.rotPivotOffset.z);
	if (jphPivotOffset != JPH::Vec3::sZero())
	{
		JPH::OffsetCenterOfMassShapeSettings offsetSettings(jphPivotOffset, finalShape);
		auto offsetResult = offsetSettings.Create();
		if (!offsetResult.HasError())
		{
			finalShape = offsetResult.Get();
		}
	}

	// =========================================================
	// ステップ 5: Body の作成・追加
	// =========================================================
	JPH::BodyCreationSettings creationSettings(
		finalShape,
		JPH::RVec3(initData.pos.x, initData.pos.y, initData.pos.z),
		JPH::Quat(initData.rot.x, initData.rot.y, initData.rot.z, initData.rot.w),
		initData.motionType,
		initData.layer
	);

	creationSettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
	creationSettings.mMassPropertiesOverride.mMass = initData.mass;
	creationSettings.mMotionQuality = initData.motionQuality;
	creationSettings.mUserData = initData.userData;
	creationSettings.mIsSensor = initData.isSensor;
	creationSettings.mFriction = initData.friction;
	creationSettings.mRestitution = initData.restitution;
	creationSettings.mLinearDamping = initData.linearDamping;
	creationSettings.mAngularDamping = initData.angularDamping;
	creationSettings.mEnhancedInternalEdgeRemoval = true;
	creationSettings.mAllowSleeping = initData.allowSleeping;

	m_bodyID = bodyInterface.CreateAndAddBody(
		creationSettings,
		initData.isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate
	);

	return true;
}

// 1. モデル版 Init
bool PhysicsComponent::Init(const std::string& path, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	std::shared_ptr<KdGLTFModel> spModel = KdLoadGLTFModel(path);
	if (!spModel) return false;

	std::vector<Math::Vector3> allVertices;
	std::vector<unsigned int>  allIndices;

	for (const auto& node : spModel->Nodes) {
		if (!node.IsMesh) continue;
		const auto& mesh = node.Mesh;
		unsigned int vertexOffset = static_cast<unsigned int>(allVertices.size());

		for (const auto& vertex : mesh.Vertices) {
			allVertices.push_back(vertex.Pos);
		}
		for (const auto& face : mesh.Faces) {
			allIndices.push_back(vertexOffset + face.Idx[0]);
			allIndices.push_back(vertexOffset + face.Idx[1]);
			allIndices.push_back(vertexOffset + face.Idx[2]);
		}
	}

	if (allVertices.empty() || allIndices.empty()) return false;

	JPH::VertexList jphVertices;
	jphVertices.reserve(allVertices.size());
	for (const auto& v : allVertices) {
		jphVertices.push_back(JPH::Float3(v.x, v.y, v.z));
	}

	JPH::IndexedTriangleList jphTriangles;
	jphTriangles.reserve(allIndices.size() / 3);
	for (size_t i = 0; i < allIndices.size(); i += 3) {
		jphTriangles.push_back(JPH::IndexedTriangle(allIndices[i], allIndices[i + 1], allIndices[i + 2]));
	}

	JPH::ShapeRefC finalShape;
	if (initData.motionType != JPH::EMotionType::Dynamic)
	{
		JPH::MeshShapeSettings meshSettings(jphVertices, jphTriangles);

		// 1. アクティブエッジ（Ghost Collision対策）の有効化設定
		// 隣り合うポリゴンの角度差が小さい場合、継ぎ目の「法線（跳ねる方向）」を滑らかに補正します
		// 50度〜60度以下の緩やかな斜面の継ぎ目を「障害物」として判定しなくなります
		meshSettings.mActiveEdgeCosThresholdAngle = cosf(JPH::DegreesToRadians(50.0f));

		// 2. 形状の生成
		auto result = meshSettings.Create();
		if (result.HasError()) return false;
		finalShape = result.Get();
	}
	else
	{	
		// 【Dynamic用】
		// CompoundShapeにまとめる
		JPH::StaticCompoundShapeSettings compoundSettings;

		for (const auto& node : spModel->Nodes)
		{
			if (!node.IsMesh || node.Mesh.Vertices.empty()) continue;

			// ノードごとの頂点リストを抽出
			std::vector<JPH::Vec3> nodeVertices;
			nodeVertices.reserve(node.Mesh.Vertices.size());
			for (const auto& v : node.Mesh.Vertices) {
				nodeVertices.push_back(JPH::Vec3(v.Pos.x, v.Pos.y, v.Pos.z));
			}

			// パーツ単位で ConvexHullShape（凸包）を作成
			JPH::ConvexHullShapeSettings convexSettings(nodeVertices.data(), static_cast<int>(nodeVertices.size()));
			JPH::Shape::ShapeResult subShapeResult = convexSettings.Create();

			if (subShapeResult.IsValid())
			{
				// 位置・回転のオフセットなし（Vec3::sZero(), Quat::sIdentity()）でサブシェイプとして追加
				compoundSettings.AddShape(
					JPH::Vec3::sZero(),
					JPH::Quat::sIdentity(),
					subShapeResult.Get()
				);
			}
		}

		// もしノード分割がなく単一メッシュだった場合のフォールバック（全体のConvex化）
		if (compoundSettings.mSubShapes.empty())
		{
			std::vector<JPH::Vec3> convexVertices;
			convexVertices.reserve(allVertices.size());
			for (const auto& v : allVertices) {
				convexVertices.push_back(JPH::Vec3(v.x, v.y, v.z));
			}
			JPH::ConvexHullShapeSettings convexSettings(convexVertices.data(), static_cast<int>(convexVertices.size()));
			finalShape = convexSettings.Create().Get();
		}
		else
		{
			// 構築したCompoundShapeを確定
			JPH::Shape::ShapeResult result = compoundSettings.Create();
			if (result.HasError()) return false;
			finalShape = result.Get();
		}
	}

	JPH::Vec3 jphScale(initData.scale.x, initData.scale.y, initData.scale.z);

	// 単位スケール (1, 1, 1) でなければ ScaledShape を適用
	if (jphScale != JPH::Vec3::sReplicate(1.0f))
	{
		JPH::ScaledShapeSettings scaledSettings(finalShape, jphScale);
		auto scaledResult = scaledSettings.Create();
		if (scaledResult.HasError()) return false;

		finalShape = scaledResult.Get(); // スケール適用後の Shape で上書き
	}

	JPH::BodyCreationSettings creationSettings(
		finalShape,
		JPH::RVec3(initData.pos.x, initData.pos.y, initData.pos.z),
		JPH::Quat(initData.rot.x, initData.rot.y, initData.rot.z, initData.rot.w),
		initData.motionType,
		initData.layer
	);

	creationSettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
	creationSettings.mMassPropertiesOverride.mMass = initData.mass;
	creationSettings.mMotionQuality = initData.motionQuality;
	creationSettings.mUserData = initData.userData;
	creationSettings.mIsSensor = initData.isSensor;
	creationSettings.mFriction = initData.friction;
	creationSettings.mRestitution = initData.restitution;
	creationSettings.mLinearDamping = initData.linearDamping;
	creationSettings.mAngularDamping = initData.angularDamping;

	m_bodyID = bodyInterface.CreateAndAddBody(
		creationSettings,
		initData.isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate
	);

	return true;
}

// 2. 球体版 Init
void PhysicsComponent::Init(float radius, PhysicsInitData initData)
{
	m_isStatic = initData.isStatic;
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	JPH::SphereShapeSettings sphereSettings(radius);
	JPH::ShapeRefC ballShape = sphereSettings.Create().Get();

	JPH::BodyCreationSettings creationSettings(
		ballShape,
		JPH::RVec3(initData.pos.x, initData.pos.y, initData.pos.z),
		JPH::Quat(initData.rot.x, initData.rot.y, initData.rot.z, initData.rot.w),
		initData.motionType,
		initData.layer
	);

	creationSettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
	creationSettings.mMassPropertiesOverride.mMass = initData.mass;
	creationSettings.mMotionQuality = initData.motionQuality;
	creationSettings.mUserData = initData.userData;
	creationSettings.mIsSensor = initData.isSensor;
	creationSettings.mFriction = initData.friction;
	creationSettings.mRestitution = initData.restitution;
	creationSettings.mLinearDamping = initData.linearDamping;
	creationSettings.mAngularDamping = initData.angularDamping;

	m_bodyID = bodyInterface.CreateAndAddBody(
		creationSettings,
		initData.isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate
	);
}

// 3. 箱型 Init（修正済み）
void PhysicsComponent::Init(const Math::Vector3& halfExtents, const PhysicsInitData& initData)
{
	m_isStatic = initData.isStatic;
	JPH::BodyInterface& bodyInterface = PHYSICSMGR.GetBodyInterface();

	JPH::BoxShapeSettings boxSettings(JPH::Vec3(halfExtents.x, halfExtents.y, halfExtents.z));
	JPH::ShapeRefC shape = boxSettings.Create().Get();

	JPH::BodyCreationSettings bodySettings(
		shape,
		JPH::RVec3(initData.pos.x, initData.pos.y, initData.pos.z),
		JPH::Quat(initData.rot.x, initData.rot.y, initData.rot.z, initData.rot.w),
		initData.motionType,
		initData.layer
	);

	bodySettings.mOverrideMassProperties = JPH::EOverrideMassProperties::CalculateInertia;
	bodySettings.mMassPropertiesOverride.mMass = initData.mass;
	bodySettings.mMotionQuality = initData.motionQuality;
	bodySettings.mFriction = initData.friction;
	bodySettings.mRestitution = initData.restitution;
	bodySettings.mLinearDamping = initData.linearDamping;
	bodySettings.mAngularDamping = initData.angularDamping;
	bodySettings.mUserData = initData.userData;
	bodySettings.mIsSensor = initData.isSensor; // ★正しく反映されるよう修正

	m_bodyID = bodyInterface.CreateAndAddBody(
		bodySettings,
		initData.isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate
	);
}

void PhysicsComponent::SetFriction(float friction)
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
	JPH::BodyID bodyID = m_bodyID;

	if (!bodyID.IsInvalid()) {
		bodyInterface.SetFriction(bodyID, friction);
	}
}

void PhysicsComponent::SetRestitution(float restitution)
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
	JPH::BodyID bodyID = m_bodyID;

	if (!bodyID.IsInvalid()) {
		bodyInterface.SetRestitution(bodyID, restitution);
	}
}

void PhysicsComponent::SetDamping(float linearDamp, float angularDamp)
{
	//動かないものには設定しない
	if (m_isStatic)return;

	JPH::BodyID bodyID = m_bodyID;

	// 💡 m_physicsSystem は JPH::PhysicsSystem のポインタ
	JPH::BodyLockWrite lock(PHYSICSMGR.GetSystem().GetBodyLockInterface(), bodyID);

	if (lock.Succeeded()) {
		JPH::Body& body = lock.GetBody();

		// 静的(Static)ボディ以外なら MotionProperties を取得して変更可能
		if (auto* motionProps = body.GetMotionProperties()) {
			motionProps->SetLinearDamping(linearDamp);
			motionProps->SetAngularDamping(angularDamp); // ★回転の減衰を設定！
		}
	}
}

void PhysicsComponent::SetPosition(const JPH::RVec3& pos)
{
	if (m_bodyID.IsInvalid()) return;

	// Jolt Physics の BodyInterface を取得して座標を書き換える
	// (EActivation::Activate を渡すことで、休止状態の物理ボディも起こす)
	PHYSICSMGR.GetSystem().GetBodyInterface().SetPosition(
		m_bodyID,
		pos,
		JPH::EActivation::DontActivate
	);
}

void PhysicsComponent::SetRotation(const JPH::Quat& rotation)
{
	if (m_bodyID.IsInvalid()) return;

	// Jolt Physics の BodyInterface を取得して回転を書き換える
	// (EActivation::Activate を渡すことで、休止状態の物理ボディも起こす)
	PHYSICSMGR.GetSystem().GetBodyInterface().SetRotation(
		m_bodyID,
		rotation,
		JPH::EActivation::DontActivate
	);
}

void PhysicsComponent::AddImpulse(const JPH::Vec3& inForce)
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
	JPH::BodyID bodyID = m_bodyID;

	if (!bodyID.IsInvalid() && !m_isStatic) {
		bodyInterface.AddImpulse(bodyID, inForce);
	}
}

//void PhysicsComponent::SetSpeed(const float& newSpeed)
//{
//	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
//
//	// 1. 現在の速度ベクトルを取得
//	JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(m_bodyID);
//
//	// 速度がほぼゼロ（停止中）の場合は向きが計算できないので処理をスキップ
//	if (currentVel.LengthSq() < 0.0001f) {
//		return;
//	}
//
//	// 2. 正規化（長さ1の「向きベクトル」を取得）して、新しいスピードを掛ける
//	JPH::Vec3 newVel = currentVel.Normalized() * newSpeed;
//
//	// 3. 速度を再設定
//	bodyInterface.SetLinearVelocity(m_bodyID, newVel);
//}
//
//void PhysicsComponent::SetDirection(const Math::Vector3& newDir)
//{
//	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
//
//	// 1. 現在の速度ベクトルから「現在のスピード（長さ）」を取得
//	JPH::Vec3 currentVel = bodyInterface.GetLinearVelocity(m_bodyID);
//	float currentSpeed = currentVel.Length();
//
//	// 2. 新しい方向ベクトルの正規化（長さを1にする）
//	JPH::Vec3 joltDir(newDir.x, newDir.y, newDir.z);
//	if (joltDir.LengthSq() < 0.0001f) {
//		return; // 入力方向がゼロなら何もしない
//	}
//	JPH::Vec3 normalizedDir = joltDir.Normalized();
//
//	// 3. 「新しい向き」 × 「元のスピード」 で新しい速度ベクトルを作る
//	JPH::Vec3 newVel = normalizedDir * currentSpeed;
//
//	// 4. 速度を再設定
//	bodyInterface.SetLinearVelocity(m_bodyID, newVel);
//}

void PhysicsComponent::SetLinearVelocity(const JPH::Vec3& newVel)
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// 設定
	bodyInterface.SetLinearVelocity(m_bodyID, newVel);
}

void PhysicsComponent::SetAngularVelocity(const JPH::Vec3& newVec)
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// 設定
	bodyInterface.SetAngularVelocity(m_bodyID, newVec);
}

void PhysicsComponent::ActivateBody()
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// 活性化
	bodyInterface.ActivateBody(m_bodyID);
}

void PhysicsComponent::DeactivateBody()
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// 非活性化
	bodyInterface.DeactivateBody(m_bodyID);
}

bool PhysicsComponent::IsActive() const
{
	return PHYSICSMGR.GetBodyInterface().IsActive(m_bodyID);
}

void PhysicsComponent::RemoveBody()const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// BodyIDの有効確認
	if (!m_bodyID.IsInvalid())
	{
		// 世界に存在していることを確認
		if (bodyInterface.IsAdded(m_bodyID))
		{
			// Joltのワールドから取り除く
			bodyInterface.RemoveBody(m_bodyID);
		}
	}
}

void PhysicsComponent::AddBody()const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	// BodyIDの有効確認
	if (!m_bodyID.IsInvalid())
	{
		// 世界に存在していない事を確認
		if (!bodyInterface.IsAdded(m_bodyID))
		{
			// Joltのワールドに追加
			bodyInterface.AddBody(m_bodyID, m_isStatic ? JPH::EActivation::DontActivate : JPH::EActivation::Activate);
		}
	}
}

void PhysicsComponent::Sync(Math::Vector3& outPos, Math::Quaternion& outRot)
{
	if (m_isStatic) return; // 静的なものは同期不要

	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
	JPH::BodyID bodyID = m_bodyID;

	if (!bodyID.IsInvalid() && bodyInterface.IsAdded(bodyID)) {
		// Joltから値を取得
		JPH::RVec3 pos = bodyInterface.GetPosition(bodyID);
		JPH::Quat rot = bodyInterface.GetRotation(bodyID);

		// 呼び出し元の変数（座標）に格納
		outPos = Math::Vector3(pos.GetX(), pos.GetY(), pos.GetZ());
		outRot = Math::Quaternion(rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW());
	}
}

float PhysicsComponent::GetMass() const
{
	if (m_bodyID.IsInvalid()) return 1.0f;

	JPH::BodyLockRead lock(PHYSICSMGR.GetSystem().GetBodyLockInterface(), m_bodyID);
	if (lock.Succeeded())
	{
		const JPH::Body& body = lock.GetBody();
		// Dynamic ボディの場合は MotionProperties から逆質量を取得
		if (const auto* motionProps = body.GetMotionProperties())
		{
			float invMass = motionProps->GetInverseMass();
			if (invMass > 0.0f) return 1.0f / invMass; // 逆数の逆数で質量を返す
		}
	}
	return 1.0f; // デフォルト値
}

const JPH::Vec3& PhysicsComponent::GetPosition() const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	return bodyInterface.GetPosition(m_bodyID);
}

const JPH::Quat& PhysicsComponent::GetRotation() const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	return bodyInterface.GetRotation(m_bodyID);
}

const JPH::Vec3& PhysicsComponent::GetLinearVelocity() const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	return bodyInterface.GetLinearVelocity(m_bodyID);
}

const JPH::Vec3& PhysicsComponent::GetAngularVelocity() const
{
	auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

	return bodyInterface.GetAngularVelocity(m_bodyID);
}

void PhysicsComponent::Release()
{
	if (!m_bodyID.IsInvalid()) {
		// PhysicsManagerやPhysicsSystemからBodyInterfaceを取得
		auto& bodyInterface = PHYSICSMGR.GetBodyInterface();

		// 世界に存在していたら削除する
		if (bodyInterface.IsAdded(m_bodyID))
		{
			bodyInterface.RemoveBody(m_bodyID);
		}

		// メモリを解放する
		bodyInterface.DestroyBody(m_bodyID);

		m_bodyID = JPH::BodyID(); // IDを無効化
	}
}
