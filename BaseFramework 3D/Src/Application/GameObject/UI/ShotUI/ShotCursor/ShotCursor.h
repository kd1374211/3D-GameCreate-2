#pragma once

class ShotCursor : public KdGameObject
{
public:

	ShotCursor() { Setup(); }
	~ShotCursor() override = default;

	// --- 基本サイクル ---
	void DrawSprite() override;

	// --- 設定 ---
	void SetIsDraw(bool isDraw) { m_isDraw = isDraw; }					// 描画フラグセッター
	void SetDrawPos(const Math::Vector2& pos) { m_drawPos = pos; }		// 描画位置セッター

private:

	struct ShotCursorConsts
	{
		// 画像
		static constexpr const char* RingTexPath = "Asset/Textures/ShotUI/Ring.png";
	};

	void Setup();

	// --- メンバ変数 ---

	// リング
	std::shared_ptr<KdTexture> m_shotCursorTex = nullptr;

	// 描画フラグ
	bool m_isDraw = false;

	// 描画位置
	Math::Vector2 m_drawPos = Math::Vector2::Zero;
};