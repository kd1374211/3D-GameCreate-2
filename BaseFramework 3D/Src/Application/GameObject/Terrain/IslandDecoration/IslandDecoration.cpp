#include "IslandDecoration.h"

// 定数
#include "../../../Const/Function.h"

IslandDecoration::IslandDecoration(const std::string& modelPath, const Math::Vector3& pos, const Math::Vector3& rot, const Math::Vector3& scale, int poolIndex)
	: m_index(poolIndex)
{
	// poolIndex ごとの固定の BodyID で作る（見下ろしカメラには登録しない）
	SetupTerrain(modelPath, pos, ConvertEulerVec3ToQuat(rot), scale,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kDecorationBeginIndex + poolIndex), false);

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("IslandDecoration" + std::to_string(poolIndex));
}

// 裏シミュレーション用のクローン生成
std::shared_ptr<TerrainBase> IslandDecoration::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::shared_ptr<IslandDecoration>(new IslandDecoration());
	clone->CopyBaseSimulationData(*this, simWorld);
	clone->m_index = m_index;
	return clone;
}