#include "SpeedUpArea.h"

// 定数
#include "../../../../Const/Function.h"

// ステージ・シーン
#include "../../../../StageManager/StageManager.h"
#include "../../../../Scene/SceneManager.h"

// エフェクト・物理
#include "../../../Effect/EffectManager.h"
#include "../../../../Physics/PhysicsManager.h"

SpeedUpArea::SpeedUpArea(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& size, int poolIndex)
{
	// センサーの箱ボディ（固定の BodyID）を作り、座標・スケール・ワールド行列を設定する
	SetupSensorArea(pos, ConvertEulerVec3ToQuat(rot), size, Layers::SPEEDUPAREA,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kGimmickBeginIndex + poolIndex));

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Gimmick" + std::to_string(poolIndex));

	// モデルの用意
	SetupModels();
}

// ============================================================
// 基本サイクル
// ============================================================

void SpeedUpArea::Update()
{
	// 裏シミュレーション用ならエフェクトを出さない
	if (IsSimulation()) return;

	// ゲームdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// サイズとdtから出現頻度を補正して、出現チャージを増加
	m_particleCharge += SpeedUpAreaConsts::SpeedParticleBaseSpawnRate * m_scale.x * m_scale.y * m_scale.z * gameDt;

	// １を超えている間パーティクル召喚
	while (m_particleCharge >= 1.0f)
	{
		// 範囲内のランダムな位置を決める
		const Math::Vector3 spawnPos = CalcParticleSpawnPos();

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

void SpeedUpArea::DrawEffect()
{
	if (IsSimulation() || !m_model || !m_isDraw) return;

	// 一括描画に登録
	KdShaderManager::Instance().RegisterSeamlessArea(static_cast<uint32_t>(SeamlessAreaType::SpeedUpArea), m_model, m_mWorld);
}

// ============================================================
// 初期化
// ============================================================

void SpeedUpArea::SetupModels()
{
	m_model = KdAssets::Instance().m_modeldatas.GetData(SpeedUpAreaConsts::AreaModelPath);

	const uint32_t groupID = static_cast<uint32_t>(SeamlessAreaType::SpeedUpArea);
	if (!KdShaderManager::Instance().HasSeamlessAreaParams(groupID))
	{
		SeamlessTopWorldTexParams topParams;
		topParams.topTex = KdAssets::Instance().m_textures.GetData(SpeedUpAreaConsts::TopArrowTexPath);
		topParams.tileSize = SpeedUpAreaConsts::TopArrowTileSize;
		KdShaderManager::Instance().SetSeamlessAreaParams(groupID, topParams);
	}
}

// ============================================================
// パーティクル
// ============================================================

Math::Vector3 SpeedUpArea::CalcParticleSpawnPos() const
{
	// ローカル座標でランダムに決める（XZは中心基準、Yは基準が底面なのでスケールをそのまま使う）
	// ※乱数を呼ぶ順番（x → y → z）を変えないこと
	const Math::Vector3 radius = m_scale / 2.0f;
	Math::Vector3 localPos = Math::Vector3::Zero;
	localPos.x = KdRandom::GetFloat(-radius.x, radius.x);
	localPos.y = KdRandom::GetFloat(0.0f, m_scale.y);
	localPos.z = KdRandom::GetFloat(-radius.z, radius.z);

	// エリアの回転を加えて、ワールド座標にする
	return m_pos + Math::Vector3::Transform(localPos, m_rot);
}

// ============================================================
// 裏シミュレーション
// ============================================================

std::shared_ptr<TerrainBase> SpeedUpArea::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<SpeedUpArea>(new SpeedUpArea());
	clone->CopyBaseSimulationData(*this, simWorld);
	return clone;
}