#pragma once
#include "../PinBase/PinBase.h"

class NormalPin : public PinBase
{
public:

	NormalPin(const Math::Vector3& startPos, const Math::Quaternion& startRot, int poolIndex);
	~NormalPin() override = default;

private:

	// このクラスの定数
	struct NormalPinConsts
	{
		// モデル
		static inline const std::string ModelPath = "Asset/Models/Pin/Draw/pin.gltf";

		// 物理パラメータ
		static constexpr PinPhysicsParams Physics =
		{
			.mass = 1.6f,
			.friction = 0.25f,
			.restitution = 0.5f,
			.linearDamping = 1.0f,
			.angularDamping = 1.0f
		};
	};
};