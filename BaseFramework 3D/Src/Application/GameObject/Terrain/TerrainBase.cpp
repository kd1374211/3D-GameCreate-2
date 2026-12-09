#include "TerrainBase.h"

// カメラ
#include "../Camera/CameraBase.h"
#include "../Camera/CameraManager.h"

// ============================================================
// 基本サイクル
// ============================================================

void TerrainBase::DrawLit()
{
	if (!m_model || !m_isDraw) return;

	// トゥーン切り替え
	KdShaderManager::Instance().m_StandardShader.SetToonEnable(true);

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);

	// アウトラインを切り替えて再度描画
	KdShaderManager::Instance().m_StandardShader.SetOutLineEnable(true);
	KdShaderManager::Instance().m_StandardShader.SetToonEnable(false);

	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);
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
	// モデル
	m_model = KdAssets::Instance().m_modeldatas.GetData(modelPath);

	// 物理Initに投げるパラメータ設定（静的な地形）
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = rot;
	initData.scale = scale;
	initData.motionType = JPH::EMotionType::Static;
	initData.isStatic = true;
	initData.layer = Layers::TERRAIN;
	initData.userData = reinterpret_cast<JPH::uint64>(this);
	initData.bodyID = bodyID;

	// ファイルパスを渡すだけで、ロードから Jolt への地形登録まで行う（失敗した場合はボディが無効のまま）
	m_cPhysics = std::make_shared<PhysicsComponent>();
	m_cPhysics->InitTerrainModel(modelPath, initData);

	// 情報設定
	m_pos = pos;
	m_rot = rot;
	m_scale = scale;
	m_mWorld = Math::Matrix::CreateScale(m_scale) * Math::Matrix::CreateFromQuaternion(m_rot) * Math::Matrix::CreateTranslation(m_pos);

	// カメラに登録
	RegistToCamera(isRegistToLDCamera);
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
			false
		);
	}
}