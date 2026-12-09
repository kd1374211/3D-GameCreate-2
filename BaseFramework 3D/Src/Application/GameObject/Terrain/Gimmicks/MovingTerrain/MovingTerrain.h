#pragma once
#include "../../TerrainBase.h"
#include "../../../../Const/VariantParamData.h"

class MovingTerrain : public TerrainBase
{
public:

	MovingTerrain(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& sca, const MovingParams& param, int poolIndex);
	~MovingTerrain() override = default;

	// --- 基本サイクル ---
	void JoltUpdate(float fixedDeltaTime) override;		// 移動速度の設定
	void PostJoltUpdate() override;						// 確定座標の反映と、補間用の速度の保存
	void PostUpdate() override;							// 補間した描画行列の作成
	void DrawUnLit() override;

	// --- 裏シミュレーション ---
	// クローン生成（移動パラメータ・現在進捗も複製）
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	MovingTerrain() = default;

	// クラス内定数
	struct MovingTerrainConsts
	{
		static constexpr float MinCycleTime = 0.01f;		// これより合計サイクル時間が短ければ動かさない
		static constexpr float TimeEpsilon = 1e-6f;			// 残り時間がほぼ0とみなす値
		static constexpr float DistEpsilon = 1e-5f;			// 距離がほぼ0とみなす値
		static constexpr float ProgressEpsilon = 1e-5f;		// 到達とみなす進行度の誤差
		static constexpr float SpeedEpsilon = 1e-5f;		// 速度がほぼ0とみなす値
	};

	// --- 移動の計算 ---
	float CalcDistToNextPoint(int fromIndex) const;			// fromIndex の点から次の点までの距離
	Math::Vector3 CalcVecToNextPoint(int fromIndex) const;	// fromIndex の点から次の点への方向と距離を合わせたベクトル
	void UpdatePoints();									// 現在点と次の点の位置を更新
	void CalcTotalCycleTime();								// 1周にかかる合計時間を計算

	// --- メンバ変数 ---

	// パラメータ
	MovingParams m_param;

	// 待機（初期は待機せず、スタート地点から最初の中継点へ移動を始める）
	bool m_isWait = false;
	float m_waitTime = 0.0f;

	// 停止点の合計数
	int m_totalStopPoint = 0;
	// 現在の点の番号（次の目標は、この次の番号）
	int m_currentPointIndex = 0;
	// チェックポイントをまとめる（スタート・中継点・ゴール）
	std::vector<Math::Vector3> m_combinedWayPoints;
	// 1周にかかる合計時間
	float m_totalCycleTime = 0.0f;

	// 現在の点から次の点までの進行度（0.0〜1.0）
	float m_progress = 0.0f;
	// 現在の点と次の点の距離
	float m_distToNextPoint = 0.0f;

	// デバッグ用ウェイポイントドット
	Math::Vector3 m_modelCenterPos = Math::Vector3::Zero;
	std::shared_ptr<KdModelData> m_wayPointDotModel = nullptr;
};