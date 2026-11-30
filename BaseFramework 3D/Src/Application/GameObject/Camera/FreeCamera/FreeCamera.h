#pragma once
#include "../CameraBase.h"

//ステージを真上から見下ろすカメラ
class FreeCamera :public CameraBase
{
public:
	FreeCamera() {}
	~FreeCamera()		override {}

	void Init()				override;
	void Update()			override;
	void PostUpdate()		override;

private:

	// クラス内定数
	struct FreeCameraConsts
	{
		// カメラ移動関連
		static constexpr float CameraMoveSpeed = 6.0f;	// カメラ移動速度

		static constexpr float CameraMoveMinXZ = -40.0f;
		static constexpr float CameraMoveMaxXZ = 40.0f;
		static constexpr float CameraMoveMinY = -10.0f;
		static constexpr float CameraMoveMaxY = 20.0f;

		// カメラ当たり判定
		static constexpr float CamHitRadius = 0.25f;
	};

	// 移動量
	Math::Vector3 m_move = Math::Vector3::Zero;
};