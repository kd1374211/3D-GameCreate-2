#include "TerrainBase.h"

// カメラ
#include "../Camera/CameraBase.h"
#include "../Camera/CameraManager.h"

// シーン
#include "../../Scene/SceneManager.h"

namespace
{
	// JPH::Vec3 → Math::Vector3
	Math::Vector3 ToVec3(const JPH::Vec3& v)
	{
		return Math::Vector3(v.GetX(), v.GetY(), v.GetZ());
	}
}

// ============================================================
// 基本サイクル
// ============================================================

void TerrainBase::DrawLit()
{
	if (!m_model || !m_isDraw) return;

	auto& shader = KdShaderManager::Instance().m_StandardShader;

	// トゥーンを有効にして描画
	shader.SetToonEnable(true);
	shader.DrawModel(*m_model, m_mWorld);

	// アウトラインに切り替えて再度描画
	shader.SetOutLineEnable(true);
	shader.SetToonEnable(false);
	shader.DrawModel(*m_model, m_mWorld);

	// 描画状態を元に戻す（他のオブジェクトの描画に影響させない）
	shader.SetOutLineEnable(false);
	shader.SetToonEnable(false);
}

void TerrainBase::GenerateDepthMapFromLight()
{
	if (!m_model || !m_isDraw) return;

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
}

// ============================================================
// カメラ・物理ボディ
// ============================================================

void TerrainBase::RegistToCamera(bool isRegistToLDCamera)
{
	const JPH::BodyID& bodyID = GetBodyID();
	if (bodyID.IsInvalid()) return;

	// GameCam・FreeCam・DebugCam は、あれば登録する
	for (const CameraType type : { CameraType::Game_Normal, CameraType::Game_FreeCam, CameraType::Debug })
	{
		if (const auto cam = CAMERAMGR.GetCamera(type).lock())
		{
			cam->RegistHitObject(bodyID);
		}
	}

	// フラグがあれば見下ろしカメラにも登録
	if (isRegistToLDCamera)
	{
		if (const auto ldCam = CAMERAMGR.GetCamera(CameraType::Game_LookingDown).lock())
		{
			ldCam->RegistHitObject(bodyID);
		}
	}
}

const JPH::BodyID& TerrainBase::GetBodyID() const
{
	static const JPH::BodyID invalidBodyID;
	return m_cPhysics ? m_cPhysics->GetBodyID() : invalidBodyID;
}

void TerrainBase::ReleasePhysics()
{
	if (m_cPhysics)
	{
		m_cPhysics->DestroyBody();
	}
}

// ============================================================
// 初期化（派生クラス向け）
// ============================================================

void TerrainBase::SetupTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot,
	const Math::Vector3& scale, const JPH::BodyID& bodyID, bool isRegistToLDCamera)
{
	// 物理Initに投げるパラメータ設定（静的な地形）
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = rot;
	initData.scale = scale;
	initData.motionType = JPH::EMotionType::Static;
	initData.isStatic = true;
	initData.layer = Layers::TERRAIN;
	initData.bodyID = bodyID;

	SetupModelTerrain(modelPath, initData, isRegistToLDCamera);
}

void TerrainBase::SetupKinematicTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot,
	const Math::Vector3& scale, const JPH::BodyID& bodyID, const Math::Vector3& rotPivotOffset)
{
	// 物理Initに投げるパラメータ設定（動く地形）
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = rot;
	initData.scale = scale;
	initData.rotPivotOffset = rotPivotOffset;
	initData.motionType = JPH::EMotionType::Kinematic;
	initData.isStatic = false;
	initData.layer = Layers::TERRAIN;
	initData.allowSleeping = false;		// 動き続けるので、スリープさせない
	initData.bodyID = bodyID;

	// 見下ろしカメラにも登録する
	SetupModelTerrain(modelPath, initData, true);
}

void TerrainBase::SetupSensorArea(const Math::Vector3& pos, const Math::Quaternion& rot, const Math::Vector3& size, decltype(PhysicsInitData::layer) layer, const JPH::BodyID& bodyID)
{
	// 物理Initに投げるパラメータ設定（静的なセンサー）
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = rot;
	initData.motionType = JPH::EMotionType::Static;
	initData.isStatic = true;
	initData.isSensor = true;
	initData.layer = layer;
	initData.userData = reinterpret_cast<JPH::uint64>(this);
	initData.bodyID = bodyID;

	// 箱の半サイズを渡して、ボディを作る
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->Init(size * 0.5f, initData);

	// 情報設定
	m_pos = pos;
	m_rot = rot;
	m_scale = size;
	RefreshWorldMatrix();
}

// ============================================================
// 物理との同期・補間（動く地形向け）
// ============================================================

void TerrainBase::SyncFromPhysics()
{
	if (!m_cPhysics) return;

	// 1. Step直後の最新の「確定」座標・回転をメンバに反映
	m_cPhysics->Sync(m_pos, m_rot);

	// 2. PostUpdate の補間で使う速度を保存
	m_cachedLinearVel = ToVec3(m_cPhysics->GetLinearVelocity());
	m_cachedAngularVel = ToVec3(m_cPhysics->GetAngularVelocity());
}

void TerrainBase::UpdateDrawMatrix(const Math::Vector3& pivotPos)
{
	// 描画用の座標・回転（m_pos / m_rot は物理確定値のまま書き換えない）
	Math::Vector3 drawPos = m_pos;
	Math::Quaternion drawRot = m_rot;

	// Accumulate（端数時間）を使って、描画用の位置・回転を補間
	const float remainTime = SCENEMGR.GetAccumulateTime();
	if (remainTime > 0.0f)
	{
		// --- 位置の補間 ---
		drawPos += m_cachedLinearVel * remainTime;

		// --- 回転の補間 ---
		const float angSpeed = m_cachedAngularVel.Length();
		if (angSpeed > TerrainBaseConsts::AngularEpsilon)
		{
			const Math::Quaternion deltaRot = Math::Quaternion::CreateFromAxisAngle(m_cachedAngularVel / angSpeed, angSpeed * remainTime);

			// 回転軸（重心）のまわりを回るので、座標も回転軸まわりに回す
			drawPos = pivotPos + Math::Vector3::Transform(drawPos - pivotPos, deltaRot);

			drawRot = m_rot * deltaRot;
			drawRot.Normalize();
		}
	}

	// ワールド行列の合成（描画用 drawRot / drawPos を使用）
	m_mWorld = Math::Matrix::CreateScale(m_scale) * Math::Matrix::CreateFromQuaternion(drawRot) * Math::Matrix::CreateTranslation(drawPos);
}

// ============================================================
// モデル
// ============================================================

Math::Vector3 TerrainBase::GetModelCenterPos() const
{
	if (!m_model) return Math::Vector3::Zero;

	const auto node = m_model->FindNode(TerrainBaseConsts::ModelCenterNodeName);
	return node ? node->m_worldTransform.Translation() : Math::Vector3::Zero;
}

// ============================================================
// 裏シミュレーション
// ============================================================

void TerrainBase::CopyBaseSimulationData(const TerrainBase& src, PhysicsWorld* simWorld)
{
	m_pos = src.m_pos;
	m_rot = src.m_rot;
	m_scale = src.m_scale;
	m_isDraw = false;

	if (src.m_cPhysics)
	{
		m_cPhysics = std::make_shared<PhysicsComponent>();
		m_cPhysics->InitCopyFromMainWorld(
			src.GetBodyID(),
			simWorld,
			reinterpret_cast<JPH::uint64>(this),
			false	// forceStatic（true なら生成時に static へ置き換える。現在は未使用）
		);
	}
}

// ============================================================
// 初期化の共通処理
// ============================================================

void TerrainBase::SetupModelTerrain(const std::string& modelPath, PhysicsInitData& initData, bool isRegistToLDCamera)
{
	initData.userData = reinterpret_cast<JPH::uint64>(this);

	// モデル
	m_model = KdAssets::Instance().m_modeldatas.GetData(modelPath);

	// ファイルパスを渡すだけで、ロードから Jolt への地形登録まで行う（失敗した場合はボディが無効のまま）
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->InitTerrainModel(modelPath, initData);

	// 情報設定
	m_pos = initData.pos;
	m_rot = initData.rot;
	m_scale = initData.scale;
	RefreshWorldMatrix();

	// カメラに登録
	RegistToCamera(isRegistToLDCamera);
}

void TerrainBase::RefreshWorldMatrix()
{
	m_mWorld = Math::Matrix::CreateScale(m_scale) * Math::Matrix::CreateFromQuaternion(m_rot) * Math::Matrix::CreateTranslation(m_pos);
}