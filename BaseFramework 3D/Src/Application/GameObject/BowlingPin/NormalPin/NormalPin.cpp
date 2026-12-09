#include "NormalPin.h"

NormalPin::NormalPin(const Math::Vector3& startPos, const Math::Quaternion& startRot, int poolIndex)
{
	// モデルの読み込みと、物理ボディの生成
	SetupPin(NormalPinConsts::ModelPath, NormalPinConsts::Physics,
		PhysicsBodyIDs::Make(PhysicsBodyIDs::kPinBeginIndex + poolIndex), startPos, startRot);

	// DEBUG
	// 召喚したボディのIDをログに追加
	AddLogBodyID("Pin" + std::to_string(poolIndex));
}