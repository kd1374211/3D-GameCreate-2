#include "MainTerrain.h"

MainTerrain::MainTerrain(const std::string& modelPath, const Math::Vector3& pos, const Math::Quaternion& rot)
{
	// 固定の BodyID で作り、カメラには見下ろしカメラにも登録する
	SetupTerrain(modelPath, pos, rot, Math::Vector3::One,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kMainTerrainIndex), true);

	// DEBUG
	// 召喚したボディのIDをログに追加
	m_cPhysics->AddLogBodyID("MainTerrain");
}

// 裏シミュレーション用のクローン生成
std::shared_ptr<TerrainBase> MainTerrain::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<MainTerrain>(new MainTerrain());
	clone->CopyBaseSimulationData(*this, simWorld);
	return clone;
}