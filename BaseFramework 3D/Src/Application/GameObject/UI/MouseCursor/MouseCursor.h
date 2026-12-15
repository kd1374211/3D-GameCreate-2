#pragma once

// マウスカーソルの描画（カーソルのテクスチャ変更用）
class MouseCursor
{
public:

	MouseCursor() = default;
	~MouseCursor() = default;

	// カーソル描画
	void DrawCursor(const std::shared_ptr<KdTexture>& spTex, const Math::Vector2& drawPos);
};