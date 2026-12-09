#include "SpeedUpArea.h"
#include "../../../../Const/Function.h"
#include "../../../../StageManager/StageManager.h"
#include "../../../../Scene/SceneManager.h"
#include "../../../Effect/EffectManager.h"
#include "../../../../Physics/PhysicsManager.h"

SpeedUpArea::SpeedUpArea(Math::Vector3 pos, Math::Vector3 rot, Math::Vector3 size, int poolIndex)
{
	m_cPhysics = std::make_shared<PhysicsComponent>();
	Math::Quaternion quat = ConvertEulerVec3ToQuat(rot);

	//物理Initに投げるパラメータ設定
	PhysicsInitData initData = {};
	initData.pos = pos;
	initData.rot = quat;
	initData.motionType = JPH::EMotionType::Static;
	initData.isStatic = true;
	initData.isSensor = true;
	initData.layer = Layers::SPEEDUPAREA;
	initData.userData = reinterpret_cast<JPH::uint64>(this);
	initData.bodyID = PhysicsBodyIDs::Make(PhysicsBodyIDs::kGimmickBeginIndex + poolIndex);

	m_cPhysics->Init(size * 0.5f, initData);

	// DEBUG
	// 召喚したボディのIDをログに追加
	m_cPhysics->AddLogBodyID("Gimmick" + std::to_string(poolIndex));

	// 情報設定
	m_pos = pos;
	m_rot = quat;
	m_scale = size;

	Math::Matrix trans = Math::Matrix::CreateTranslation(m_pos);
	Math::Matrix rotat = Math::Matrix::CreateFromQuaternion(m_rot);
	Math::Matrix scale = Math::Matrix::CreateScale(m_scale);
	m_mWorld = scale * rotat * trans;

	Init();
}

void SpeedUpArea::Init()
{
	m_model = KdAssets::Instance().m_modeldatas.GetData("Asset/Models/Terrain/StageGimmicks/SpeedUpArea/SpeedUpArea.gltf");

	// デバッグ用
	m_frameModel = std::make_shared<KdModelData>();
	m_frameModel->Load("Asset/Models/Terrain/StageGimmicks/SpeedUpArea_Draw/SpeedUpArea_Draw.gltf");
}

void SpeedUpArea::Update()
{
	// ゲームdt取得
	float gameDt = SCENEMGR.GetDeltaGameTime();

	// サイズとdtから出現頻度を補正
	float particleCharge = SpeedUpAreaConsts::SpeedParticleBaseSpawnRate * m_scale.x * m_scale.y * m_scale.z * gameDt;
	// 出現チャージを増加
	m_particleCharge += particleCharge;

	// １を超えている間パーティクル召喚
	while (m_particleCharge >= 1.0f)
	{
		// 範囲内のランダムな位置に1つ召喚
		Math::Vector3 spawnPos = m_pos;
		Math::Vector3 radius = m_scale / 2.0f;
		spawnPos.x = KdRandom::GetFloat(m_pos.x - radius.x, m_pos.x + radius.x);
		spawnPos.y = KdRandom::GetFloat(m_pos.y, m_pos.y + m_scale.y);					// 上方向は基準が底面なのでスケールをそのまま足す
		spawnPos.z = KdRandom::GetFloat(m_pos.z - radius.z, m_pos.z + radius.z);	

		// 選ばれた出現位置に他のオブジェクトが無いかを確認
		JPH::AnyHitCollisionCollector<JPH::CollidePointCollector> collector;
		PHYSICSMGR.GetSystem().GetNarrowPhaseQuery().CollidePoint(
			JPH::Vec3(spawnPos.x, spawnPos.y, spawnPos.z),
			collector,
			{},
			GroundObjectFilter());

		// 無ければ召喚
		if (!collector.HadHit())
		{
			EFFECTMGR.SpawnEffect(spawnPos, Math::Vector3::Zero, 1.0f, EffectType::SpeedParticle);
		}

		// チャージ減少
		m_particleCharge -= 1.0f;
	}
}

void SpeedUpArea::DrawUnLit()
{
	// デバッグ中でないならリターン
	if (!STAGEMGR.IsEditMode())return;

	// デバッグ用フレームの描画
	if (m_frameModel)
	{
		KdShaderManager::Instance().m_StandardShader.DrawModel(*m_frameModel, m_mWorld);
	}
}

void SpeedUpArea::DrawEffect()
{
	if (!m_model)return;
	if (!m_isDraw)return;

	// 一括描画に登録
	KdShaderManager::Instance().RegisterSeamlessArea((uint32_t)SeamlessAreaType::SpeedUpArea, m_model, m_mWorld);
}

// 裏シミュレーション用のクローン生成
std::shared_ptr<TerrainBase> SpeedUpArea::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<SpeedUpArea>(new SpeedUpArea());
	clone->CopyBaseSimulationData(*this, simWorld);
	clone->m_scale = m_scale;
	return clone;
}
