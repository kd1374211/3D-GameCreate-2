#pragma once
#include "../../TerrainBase.h"

class SpeedUpArea : public TerrainBase
{
public:

	SpeedUpArea(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& size, int poolIndex);
	~SpeedUpArea() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawLit() override {}						// 描画しない（エフェクトのみ）
	void GenerateDepthMapFromLight() override {}	// 影は落とさない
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
		
		// モデル天面画像登録用
		static constexpr const char* TopArrowTexPath = "Asset/Models/Terrain/StageGimmicks/SpeedUpArea/SpeedUpArrow.png";
		static constexpr float TopArrowTileSize = 2.0f;
	};

	// --- 初期化 ---
	void SetupModels();

	// --- パーティクル ---
	Math::Vector3 CalcParticleSpawnPos() const;	// エリア内のランダムな出現位置（回転を考慮）

	// --- メンバ変数 ---

	// パーティクル出現用
	float m_particleCharge = 0.0f;
};