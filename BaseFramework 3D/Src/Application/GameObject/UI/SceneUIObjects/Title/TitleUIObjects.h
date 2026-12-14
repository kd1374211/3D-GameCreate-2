#pragma once
#include "../SceneUIHelper.h"

class TitleUIObject : public KdGameObject
{
public:

	TitleUIObject() { Setup(); }
	~TitleUIObject() override = default;

	// --- 基本サイクル ---
	void DrawSprite() override;

	// --- 確認 ---
	bool IsStartButtonPressed() const { return m_isStartButtonPressed; }	// スタートボタンが押されたか

private:

	// クラス内の定数
	struct TitleUIConsts
	{
		// タイトルロゴ描画位置
		static constexpr Math::Vector2 LogoDrawPos = Math::Vector2(0.0f, 150.0f);

		// スタートボタン描画位置
		static constexpr Math::Vector2 StartButtonPos = Math::Vector2(0.0f, -200.0f);

		// スタートボタン描画サイズ
		static constexpr Math::Vector2 StartButtonScale = Math::Vector2(2.0f, 2.0f);

		// 画像
		static constexpr const char* TitleLogoPath = "Asset/Textures/UI/SceneUI/Title/TitleLogo.png";
	};

	void Setup();

	// --- メンバ変数 ---

	// タイトル画像
	std::shared_ptr<KdTexture> m_titleLogoTex = nullptr;

	// マウスアイコン
	std::shared_ptr<KdTexture> m_mouseIconTex_Select = nullptr;

	// スタートボタンが押されたかを判定するためのフラグ
	bool m_isStartButtonPressed = false;
};