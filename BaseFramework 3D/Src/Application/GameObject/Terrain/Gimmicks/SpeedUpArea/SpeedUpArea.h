#pragma once
#include "../../TerrainBase.h"

class SpeedUpArea : public TerrainBase
{
public:

	SpeedUpArea(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& size, int poolIndex);
	~SpeedUpArea() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawLit() override {}
	void GenerateDepthMapFromLight() override {}	// 影は落とさない
	void DrawUnLit() override;
	void DrawEffect() override;

	// --- 裏シミュレーション ---
	// クローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	SpeedUpArea() = default;

	// クラス内定数
	struct SpeedUpAreaConsts
	{
		// 体積1.0辺りの1秒あたりのパーティクル出現数
		static constexpr float SpeedParticleBaseSpawnRate = 4.0f;

		// モデル
		static constexpr const char* AreaModelPath = "Asset/Models/Terrain/StageGimmicks/SpeedUpArea/SpeedUpArea.gltf";
		static constexpr const char* FrameModelPath = "Asset/Models/Terrain/StageGimmicks/SpeedUpArea_Draw/SpeedUpArea_Draw.gltf";	// デバッグ用
	};

	// --- 初期化 ---
	void SetupModels();

	// --- パーティクル ---
	Math::Vector3 CalcParticleSpawnPos() const;	// エリア内のランダムな出現位置（回転を考慮）

	// --- メンバ変数 ---

	// デバッグ用フレームモデル
	std::shared_ptr<KdModelData> m_frameModel = nullptr;

	// パーティクル出現用
	float m_particleCharge = 0.0f;
};