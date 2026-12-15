#pragma once

class ShotPowerBar : public KdGameObject
{
public:

	ShotPowerBar() { Setup(); }
	~ShotPowerBar() override = default;

	// --- 基本サイクル ---
	void DrawSprite() override;

	// --- 設定 ---
	void SetPower(float power) { m_drawPower = std::clamp(power, 0.0f, 1.0f); }	// パワー（0.0〜1.0）
	void SetIsDraw(bool isDraw) { m_isDraw = isDraw; }

private:

	struct ShotBarConsts
	{
		// 描画位置
		static constexpr Math::Vector2 DrawPos = Math::Vector2(-550.0f, -120.0f);

		// 画像
		static constexpr const char* FrameTexPath = "Asset/Textures/ShotUI/PowerBarFrame.png";
		static constexpr const char* BarTexPath = "Asset/Textures/ShotUI/PowerBar.png";
	};

	void Setup();

	// --- メンバ変数 ---

	// パワー
	float m_drawPower = 0.0f;

	// 画像
	std::shared_ptr<KdTexture> m_powerBarFrameTex = nullptr;
	std::shared_ptr<KdTexture> m_powerBarTex = nullptr;

	// 描画フラグ
	bool m_isDraw = false;
};