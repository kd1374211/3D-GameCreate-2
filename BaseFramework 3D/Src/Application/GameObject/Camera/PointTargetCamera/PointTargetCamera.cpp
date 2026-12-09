#include "PointTargetCamera.h"

// ============================================================
// 初期化
// ============================================================

void PointTargetCamera::Init(const Math::Vector3& targetPos)
{
	// 親クラスの初期化呼び出し
	CameraBase::Init();

	// 基準位置
	MoveTargetPoint(targetPos);
}

// ============================================================
// 基本サイクル
// ============================================================

void PointTargetCamera::PostUpdate()
{
	// 視点適応
	const Math::Matrix viewMat = DirectX::XMMatrixLookAtLH(m_viewPoint, m_targetPoint, Math::Vector3::Up);

	m_mWorld = viewMat.Invert();
}

// ============================================================
// 移動
// ============================================================

void PointTargetCamera::MoveCamera()
{
	const auto isKeyDown = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };

	// カメラ移動
	Math::Vector3 move = Math::Vector3::Zero;
	if (isKeyDown(VK_UP))    move.z += 1.0f;
	if (isKeyDown(VK_DOWN))  move.z -= 1.0f;
	if (isKeyDown(VK_LEFT))  move.x -= 1.0f;
	if (isKeyDown(VK_RIGHT)) move.x += 1.0f;
	if (isKeyDown('Z'))      move.y += 1.0f;
	if (isKeyDown('X'))      move.y -= 1.0f;

	move.Normalize();
	move *= PointTargetCameraConsts::MovePerFrame;

	// 移動を歪める
	const Math::Vector3 moveNormal = Math::Vector3::TransformNormal(move, GetRotationYMatrix());

	// 移動
	SetTargetPoint(m_targetPoint + moveNormal);
	SetViewPoint(m_viewPoint + moveNormal);
}

void PointTargetCamera::RotateCamera()
{
	// 変更前のターゲット方向を保持
	const Math::Vector3 targetDir = m_targetPoint - m_viewPoint;

	// TPSと同じように、マウスの横移動で回転（マウス固定中のみ）
	const float moveAngY = UpdateRotateYOnlyByMouse();
	if (moveAngY == 0.0f) return;

	// 回転に合わせてターゲット位置を更新
	SetTargetPoint(m_viewPoint + Math::Vector3::TransformNormal(targetDir, Math::Matrix::CreateRotationY(DirectX::XMConvertToRadians(moveAngY))));
}

// ============================================================
// ターゲット・視点
// ============================================================

void PointTargetCamera::SetTargetPoint(const Math::Vector3& target)
{
	m_targetPoint = target;
}

void PointTargetCamera::SetViewPoint(const Math::Vector3& point)
{
	m_viewPoint = point;
}

void PointTargetCamera::MoveTargetPoint(const Math::Vector3& target)
{
	SetTargetPoint(target);
	SetViewPoint(target + Math::Vector3(0.0f, PointTargetCameraConsts::ViewOffsetY, PointTargetCameraConsts::ViewOffsetZ));
	m_degAng = Math::Vector3::Zero;
}