#include "StageViewCamera.h"

// シーン
#include "../../../Scene/SceneManager.h"

void StageViewCamera::Init()
{
	// 親クラスの初期化呼び出し
	CameraBase::Init();

	// 見下ろし
	m_mLocalRot = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(StageViewCameraConsts::LookDownAngleDeg));
}

void StageViewCamera::PostUpdate()
{
	// gdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 回転
	m_angleDeg += StageViewCameraConsts::RotateSpeed * gameDt;
	if (m_angleDeg >= 360.0f) m_angleDeg -= 360.0f;

	// ターゲットの行列(有効な場合利用する)
	Math::Matrix targetMat = Math::Matrix::Identity;
	if (const auto spTarget = m_wpTarget.lock())
	{
		targetMat = Math::Matrix::CreateTranslation(spTarget->GetPos());
	}

	// カメラの位置確定
	m_mLocalPos = Math::Matrix::CreateTranslation(GetRotationMatrix().Forward() * m_viewDistance);
	m_mRotation = Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(m_angleDeg));
	m_mWorld = m_mLocalPos * m_mLocalRot * m_mRotation * targetMat;
}