#pragma once
#include "../../TerrainBase.h"
#include "../../../../Const/VariantParamData.h"

class RotatingTerrain : public TerrainBase
{
public:

	RotatingTerrain(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& sca, const RotatingParams& param, int poolIndex);
	~RotatingTerrain() override = default;

	// --- 基本サイクル ---
	void JoltUpdate(float fixedDeltaTime) override;		// バウンドモードの角速度の設定
	void PostJoltUpdate() override;						// 確定座標・回転の反映と、補間用の速度の保存
	void PostUpdate() override;							// 補間した描画行列の作成
	void DrawUnLit() override;

	// --- 裏シミュレーション ---
	// クローン生成（回転モード・現在進捗も複製）
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	RotatingTerrain() = default;

	// クラス内定数
	struct RotatingTerrainConsts
	{
		static constexpr float ProgSpeedMulti_Standard = 1.0f;
		static constexpr float ProgSpeedMulti_Reverse = -1.0f;
		static constexpr float MinBounceDeg = 1e-5f;	// バウンド角度がこれ未満なら、動かさない
	};

	// --- プログレスの向き ---
	bool IsReverse() const { return m_progSpeedMulti < 0.0f; }	// Reverse状態か
	void ProgReverse() { m_progSpeedMulti = IsReverse() ? RotatingTerrainConsts::ProgSpeedMulti_Standard : RotatingTerrainConsts::ProgSpeedMulti_Reverse; }	// Prog反転

	// --- メンバ変数 ---

	// 回転モード
	bool m_isBounceMode = false;
	float m_bounceProg = 0.0f;

	// プログレス進行速度
	float m_progSpeed = 0.0f;
	float m_progSpeedMulti = RotatingTerrainConsts::ProgSpeedMulti_Standard;

	// バウンド角度
	float m_bounceDeg = 0.1f;

	// 回転軸のワールド座標（描画の補間と、エディター用ドットの位置に使う）
	Math::Vector3 m_rotatePivotPos = Math::Vector3::Zero;

	// エディター用回転軸ドット
	std::shared_ptr<KdModelData> m_rotatePivotDotModel = nullptr;
};