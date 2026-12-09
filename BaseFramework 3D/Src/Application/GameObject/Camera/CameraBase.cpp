#include "CameraBase.h"

// 定数
#include "../../Const/DeviceAndKey.h"

// カーソル
#include "../../Cursor/CursorManager.h"

// ============================================================
// 基本サイクル
// ============================================================

void CameraBase::Init()
{
	if (!m_spCamera)
	{
		m_spCamera = std::make_shared<KdCamera>();
	}
}

void CameraBase::PreDraw()
{
	// 有効なカメラだけを、描画用に設定する
	if (!m_spCamera || !m_isDefault) return;

	m_spCamera->SetCameraMatrix(m_mWorld);
	m_spCamera->SetToShader();
}

// ============================================================
// ターゲット
// ============================================================

void CameraBase::SetTarget(const std::shared_ptr<KdGameObject>& target)
{
	if (!target) return;

	m_wpTarget = target;
}

// ============================================================
// マウスによる回転
// ============================================================

void CameraBase::UpdateRotateByMouse()
{
	// マウス固定でないならリターン
	if (!CURSOR.GetIsMouseLocked()) return;

	// マウスでカメラを回転させる
	const POINT mouseMove = CURSOR.GetFixedCursorPos();
	m_degAng.x -= mouseMove.y * CameraBaseConsts::MouseRotateSpeed;
	m_degAng.y += mouseMove.x * CameraBaseConsts::MouseRotateSpeed;

	// 縦の回転制御
	m_degAng.x = std::clamp(m_degAng.x, CameraBaseConsts::PitchMin, CameraBaseConsts::PitchMax);
}

float CameraBase::UpdateRotateYOnlyByMouse()
{
	// マウス固定でないならリターン
	if (!CURSOR.GetIsMouseLocked()) return 0.0f;

	// マウスの横移動だけでカメラを回転させる
	const POINT mouseMove = CURSOR.GetFixedCursorPos();
	const float moveAngY = mouseMove.x * CameraBaseConsts::MouseRotateSpeed;
	m_degAng.y += moveAngY;

	return moveAngY;
}

// ============================================================
// 入力
// ============================================================

bool CameraBase::IsKeyDown(int key) const
{
	const std::string& keyName = GetKeyRegistName(key);
	return KdInputManager::Instance().IsPress(keyName) || KdInputManager::Instance().IsHold(keyName);
}