#pragma once
#include "../TerrainBase.h"

class MainTerrain : public TerrainBase
{
public:

	MainTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot);
	~MainTerrain() override = default;

	// 裏シミュレーション用のクローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	MainTerrain() = default;
};