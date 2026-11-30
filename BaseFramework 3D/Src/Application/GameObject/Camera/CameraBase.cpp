#include "CameraBase.h"
#include "../../Cursor/CursorManager.h"
#include "../../Scene/SceneManager.h"

void CameraBase::Init()
{
	if (!m_spCamera)
	{
		m_spCamera = std::make_shared<KdCamera>();
	}

	// HitObjList生成
	m_hitObjList = std::make_shared<AdditionTypeBodyFilter>(true);
}

void CameraBase::PreDraw()
{
	if (!m_spCamera) { return; }
	
	//追加
	if (!m_isDefault)return;

	m_spCamera->SetCameraMatrix(m_mWorld);
	m_spCamera->SetToShader();
}

void CameraBase::SetTarget(const std::shared_ptr<KdGameObject>& target)
{
	if (!target) { return; }

	m_wpTarget = target;
}

void CameraBase::UpdateRotateByMouse()
{
	// マウス固定でないならリターン
	if (!CURSOR.GetIsMouseLocked())return;

	// マウスでカメラを回転させる処理
	POINT _nowPos = CURSOR.GetFixedCursorPos();

	POINT _mouseMove{};
	_mouseMove.x = _nowPos.x;
	_mouseMove.y = _nowPos.y;

	// 実際にカメラを回転させる処理(0.15はただの補正値)
	m_DegAng.x -= _mouseMove.y * 0.15f;
	m_DegAng.y += _mouseMove.x * 0.15f;

	// 回転制御
	m_DegAng.x = std::clamp(m_DegAng.x, -60.f, 60.f);
}

void CameraBase::UpdateRotateYOnlyByMouse()
{
	// マウス固定でないならリターン
	if (!CURSOR.GetIsMouseLocked())return;

	// マウスでカメラを回転させる処理
	POINT _nowPos = CURSOR.GetFixedCursorPos();

	POINT _mouseMove{};
	_mouseMove.x = _nowPos.x;
	_mouseMove.y = _nowPos.y;

	// 実際にカメラを回転させる処理(0.15はただの補正値)
	m_DegAng.y += _mouseMove.x * 0.15f;
}
