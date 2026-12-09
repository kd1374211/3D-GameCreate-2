#include "CameraManager.h"
#include "CameraBase.h"

// ============================================================
// 初期化
// ============================================================

void CameraManager::Init()
{
	m_activeCamera = CameraType::Game_Normal;
}

// ============================================================
// カメラの登録
// ============================================================

void CameraManager::SetCamera(CameraType type, const std::shared_ptr<CameraBase>& camera)
{
	// 有効確認
	if (!CheckValidIndex(type)) return;

	// 既にあるなら破壊
	DeleteCamera(type);

	// セット
	m_wpCamera[static_cast<size_t>(type)] = camera;
}

void CameraManager::SetDefaultCamera(CameraType type)
{
	// 有効確認
	if (!CheckValidIndex(type)) return;

	// 指定されたカメラをtrue・他をfalseに
	for (size_t i = 0; i < static_cast<size_t>(CameraType::Number); i++)
	{
		if (const auto spCamera = m_wpCamera[i].lock())
		{
			spCamera->SetIsDefault(i == static_cast<size_t>(type));
		}
	}

	// アクティブカメラを更新
	m_activeCamera = type;
}

// ============================================================
// カメラの取得
// ============================================================

std::weak_ptr<CameraBase> CameraManager::GetCamera(CameraType type) const
{
	// 無効なら通常カメラを返す
	if (!CheckValidIndex(type))
	{
		return m_wpCamera[static_cast<size_t>(CameraType::Game_Normal)];
	}

	return m_wpCamera[static_cast<size_t>(type)];
}

// ============================================================
// カメラの破壊
// ============================================================

void CameraManager::DeleteCamera(CameraType type)
{
	// 有効確認
	if (!CheckValidIndex(type)) return;

	// 存在するなら破壊
	if (const auto spCamera = m_wpCamera[static_cast<size_t>(type)].lock())
	{
		spCamera->SetExpire();
	}
}