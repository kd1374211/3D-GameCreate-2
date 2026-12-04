#include "NormalPin.h"

NormalPin::NormalPin(const Math::Vector3& startPos, const Math::Quaternion& startRot)
{
	// モデルの読み込みと、物理ボディの生成
	SetupPin(NormalPinConsts::ModelPath, NormalPinConsts::Physics, startPos, startRot);
}