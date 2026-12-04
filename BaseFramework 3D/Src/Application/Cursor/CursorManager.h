#pragma once

// カーソル画像の種類
enum class CursorTexType
{
	Normal,
	Number
};

class MouseCursor;

// マウス座標の取得・固定とカーソル描画を行うシングルトン
class CursorManager
{
public:

	static CursorManager& Instance()
	{
		static CursorManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	CursorManager(const CursorManager&) = delete;
	CursorManager& operator=(const CursorManager&) = delete;
	CursorManager(CursorManager&&) = delete;
	CursorManager& operator=(CursorManager&&) = delete;

	// --- 初期化・更新・描画 ---
	void Init();
	void Update();			// マウスの座標更新
	void DrawCursor();

	// --- 位置の取得 ---
	POINT GetFixedCursorPos() const { return m_cursorPos; }
	Math::Vector2 GetFixedCursorPosVec2() const
	{
		return Math::Vector2(static_cast<float>(m_cursorPos.x), static_cast<float>(m_cursorPos.y));
	}

	// --- 位置の設定 ---
	void SetCursorPosToCenter();
	void SetCursorToTargetPos(POINT pos);	// ウィンドウのクライアント座標で指定

	// --- マウス固定のオンオフ ---
	void LockCursor();
	void UnlockCursor();
	bool GetIsMouseLocked() const { return m_isMouseLocked; }

	// --- 表示の設定 ---
	void SetIsShowCursor(bool flg) { m_isShowCursor = flg; }
	bool GetIsShowCursor() const { return m_isShowCursor; }

	// --- カーソル画像の変更 ---
	void ChangeCursorTex(CursorTexType type) { m_currentTex = type; }

private:

	CursorManager() = default;
	~CursorManager() = default;

	// 画像生成
	void LoadCursorTextures();

	// マウス座標（ウィンドウ中心が原点・Y上向き。固定中は、中央からの移動量になる）
	POINT m_cursorPos = {};

	// 表示用カーソルオブジェクト
	std::shared_ptr<MouseCursor> m_spCursor = nullptr;

	// 現在選択中の画像と、各カーソル画像
	CursorTexType m_currentTex = CursorTexType::Normal;
	std::array<std::shared_ptr<KdTexture>, static_cast<size_t>(CursorTexType::Number)> m_cursorTex = {};

	// カーソル表示フラグ
	bool m_isShowCursor = false;

	// マウス固定フラグ
	bool m_isMouseLocked = true;
};

#define CURSOR CursorManager::Instance()