#pragma once
#include "../CameraBase.h"

// ターゲットの周りを回転するカメラ
class StageViewCamera : public CameraBase
{
public:

	StageViewCamera() = default;
	~StageViewCamera() override = default;

	// --- 基本サイクル ---
	void Init() override;
	void PostUpdate() override;

	// --- 設定 ---
	void SetViewDistance(float distance) { m_viewDistance = distance; }

private:

	// クラス内定数
	struct StageViewCameraConsts
	{
		static constexpr float RotateSpeed = 18.0f;		// 1秒あたりの回転角度（度）
		static constexpr float LookDownAngleDeg = 20.0f;	// 見下ろす角度（度）
	};

	// --- メンバ変数 ---

	// 見下ろしの回転
	Math::Matrix m_mLocalRot = Math::Matrix::Identity;

	// どれだけ離れて見るか
	float m_viewDistance = 0.0f;

	// 回転角度（Y）
	float m_angleDeg = 0.0f;
};