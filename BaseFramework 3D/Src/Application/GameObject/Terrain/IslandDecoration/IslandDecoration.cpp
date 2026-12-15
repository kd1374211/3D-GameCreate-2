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
