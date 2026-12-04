#include "CursorManager.h"

// ゲームオブジェクト
#include "../GameObject/UI/MouseCursor/MouseCursor.h"

// 定数
#include "../Const/WindowConsts.h"

// アプリケーション
#include "../main.h"

namespace
{
	// ウィンドウ中央（クライアント座標）
	constexpr POINT kCenterCursorPos =
	{
		static_cast<LONG>(WindowSizeConsts::WindowWidth / 2.0f),
		static_cast<LONG>(WindowSizeConsts::WindowHeight / 2.0f)
	};

	// 自分のウィンドウがアクティブか
	bool IsOwnWindowActive()
	{
		return GetForegroundWindow() == Application::Instance().GetWindowHandle();
	}

	// カーソル画像のパス（番号は1始まり）
	std::string GetCursorTexPath(size_t index)
	{
		return "Asset/Textures/Cursor/Cursor" + std::to_string(index + 1) + ".png";
	}

	// スクリーン座標を、ウィンドウ中心を原点・Y上向きの座標に変換する
	POINT FixCursorPos(POINT screenPos)
	{
		// クライアント座標に変換
		ScreenToClient(Application::Instance().GetWindowHandle(), &screenPos);

		// 中心を原点に
		screenPos.x -= kCenterCursorPos.x;
		screenPos.y -= kCenterCursorPos.y;

		// Y反転
		screenPos.y = -screenPos.y;

		return screenPos;
	}
}

// ============================================================
// 初期化・更新・描画
// ============================================================

void CursorManager::Init()
{
	// 画像ロード
	LoadCursorTextures();

	// カーソル召喚
	m_spCursor = std::make_shared<MouseCursor>();
}

void CursorManager::Update()
{
	// カーソル位置を取得して、修正して格納（取得に失敗したら前のフレームの値を保つ）
	POINT cursorPos;
	if (GetCursorPos(&cursorPos))
	{
		m_cursorPos = FixCursorPos(cursorPos);
	}

	// マウス固定中：自分のウィンドウがアクティブなときだけ中央に戻す。
	// 非アクティブなときは、他のウィンドウの操作を妨げず、移動量も 0 として扱う
	if (m_isMouseLocked)
	{
		if (IsOwnWindowActive())
		{
			SetCursorPosToCenter();
		}
		else
		{
			m_cursorPos = POINT{ 0, 0 };
		}
	}

	// DEBUG
	KdDebugGUI::Instance().Watch(LogSheet::General, "CursorPos", "%.2f,%.2f", static_cast<float>(m_cursorPos.x), static_cast<float>(m_cursorPos.y));
}

void CursorManager::DrawCursor()
{
	// 表示フラグがオフ、またはカーソルが未生成なら描画しない
	if (!m_isShowCursor || !m_spCursor) return;

	m_spCursor->DrawCursor(m_cursorTex[static_cast<size_t>(m_currentTex)], GetFixedCursorPosVec2());
}

// ============================================================
// 位置の設定
// ============================================================

void CursorManager::SetCursorPosToCenter()
{
	SetCursorToTargetPos(kCenterCursorPos);
}

void CursorManager::SetCursorToTargetPos(POINT pos)
{
	// クライアント座標 → スクリーン座標
	ClientToScreen(Application::Instance().GetWindowHandle(), &pos);
	SetCursorPos(pos.x, pos.y);
}

// ============================================================
// マウス固定のオンオフ
// ============================================================

void CursorManager::LockCursor()
{
	// マウス固定フラグオン
	m_isMouseLocked = true;

	// カーソル位置を中央に（自分のウィンドウがアクティブなときだけ）
	if (IsOwnWindowActive())
	{
		SetCursorPosToCenter();
	}

	// 変数を合わせる（中央からの移動量は 0）
	m_cursorPos = POINT{ 0, 0 };
}

void CursorManager::UnlockCursor()
{
	// マウス固定フラグオフ
	m_isMouseLocked = false;
}

// ============================================================
// 内部処理
// ============================================================

void CursorManager::LoadCursorTextures()
{
	for (size_t i = 0; i < m_cursorTex.size(); i++)
	{
		m_cursorTex[i] = std::make_shared<KdTexture>();
		m_cursorTex[i]->Load(GetCursorTexPath(i));
	}
}