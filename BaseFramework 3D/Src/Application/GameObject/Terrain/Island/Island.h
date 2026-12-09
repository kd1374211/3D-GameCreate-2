#pragma once
#include "../TerrainBase.h"

class Island : public TerrainBase
{
public:

	Island(const std::string& modelPath, const Math::Vector3& pos);
	~Island() override = default;

	// 裏シミュレーション用のクローン生成
	std::shared_ptr<TerrainBase> CreateSimulationClone(PhysicsWorld* simWorld) const override;

private:

	// クローン生成用デフォルトコンストラクタ
	Island() = default;
};