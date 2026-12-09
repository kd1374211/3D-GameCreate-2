#pragma once
#include "../../TerrainBase.h"
#include "../../../../Component/PhysicsComponent/PhysicsComponent.h"

class SpeedUpArea :public TerrainBase
{
public:

	SpeedUpArea(Math::Vector3 pos, Math::Vector3 rot, Math::Vector3 size, int poolIndex);
	~SpeedUpArea()override {}

	void Init()override;
	void Update()override;
	void DrawLit()override {};
	void DrawUnLit()override;
	void DrawEffect()override;

	// 裏シミュレーション用のクローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	SpeedUpArea() = default;

	// クラス内定数
	struct SpeedUpAreaConsts
	{
		// 体積1.0辺りの1秒あたりのパーティクル出現数
		static constexpr float SpeedParticleBaseSpawnRate = 4.0f;
	};

	//サイズ
	Math::Vector3 m_scale = Math::Vector3::One;

	// デバッグ用フレームモデル
	std::shared_ptr<KdModelData> m_frameModel = nullptr;

	// パーティクル出現用
	float m_particleCharge = 0.0f;
};