#pragma once
#include "../TerrainBase.h"

class IslandDecoration : public TerrainBase
{
public:

	IslandDecoration(const std::string& modelPath, const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& scale, int poolIndex);
	~IslandDecoration() override = default;

	// 裏シミュレーション用のクローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

	// 管理番号付与と取得
	void SetIndex(int index) { m_index = index; }
	int GetIndex() const { return m_index; }

private:

	// クローン生成用デフォルトコンストラクタ
	IslandDecoration() = default;

	// 管理番号
	int m_index = 0;
};