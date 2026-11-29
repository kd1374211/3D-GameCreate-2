#include "SpeedUpArea.h"
#include "../../../../Const/Function.h"
#include "../../../../StageManager/StageManager.h"
#include "../../../../Scene/SceneManager.h"
#include "../../../Effect/EffectManager.h"
#include "../../../../Physics/PhysicsManager.h"

SpeedUpArea::SpeedUpArea(Math::Vector3 pos, Math::Vector3 rot, Math::Vector3 size)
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

	m_cPhysics->Init(size * 0.5f, initData);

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

void SpeedUpArea::DrawLit()
{
	if (!m_model)return;
	if (!m_isDraw)return;

	// Z描画計算無効化
	KdShaderManager::Instance().ChangeDepthStencilState(KdDepthStencilState::ZWriteDisable);
	
	// 描画
	KdShaderManager::Instance().m_StandardShader.DrawModel(*m_model, m_mWorld);

	// 戻す
	KdShaderManager::Instance().UndoDepthStencilState();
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
