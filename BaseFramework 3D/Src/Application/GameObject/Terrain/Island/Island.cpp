#include "Island.h"

Island::Island(const std::string& modelPath, const Math::Vector3& pos)
{
	// 固定の BodyID で作り、カメラには見下ろしカメラにも登録する
	SetupTerrain(modelPath, pos, Math::Quaternion::Identity, Math::Vector3::One,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kIslandIndex), true);

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Island");
}
