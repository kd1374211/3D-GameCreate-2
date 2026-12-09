#pragma once
#include "../../TerrainBase.h"

class FinishArea : public TerrainBase
{
public:

	FinishArea(const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& size, int poolIndex);
	~FinishArea() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawLit() override {}
	void DrawUnLit() override;

	// --- 裏シミュレーション ---
	// クローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	FinishArea() = default;

	// クラス内定数
	struct FinishAreaConsts
	{
		static constexpr float TrailMoveSpeed = 1.0f;
		static constexpr int TrailCPCount = 4;						// トレイルのチェックポイント数（四隅）
		static constexpr float TexLoopSize = 1.0f;
		static constexpr float GoalLineTexSize = 32.0f;
		static constexpr const char* GoalLineTexPath = "Asset/Textures/Goal/GoalLine.png";
	};

	// --- 初期化 ---
	void SetupTrail();	// トレイルのポリゴン・チェックポイント・各面の行列を作る

	// --- トレイルの計算 ---
	float CalcTrailStart() const;	// トレイルの開始位置（0.0〜1.0）

	// --- メンバ変数 ---

	// トレイルポリゴン
	std::shared_ptr<KdSquarePolygon> m_polygon;

	// ラインの長さと移動進捗
	float m_lineLength = 0.0f;
	float m_moveProgress = 0.0f;

	// トレイルチェックポイント
	Math::Vector3 m_trailCheckPoint[FinishAreaConsts::TrailCPCount] = {};
	float m_trailFaceProgress[FinishAreaConsts::TrailCPCount] = {};
	Math::Matrix m_trailFaceMat[FinishAreaConsts::TrailCPCount] = {};
};