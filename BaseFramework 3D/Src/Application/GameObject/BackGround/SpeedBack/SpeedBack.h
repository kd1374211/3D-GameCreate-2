#pragma once

// 加速エリアに触れている間に、画面に重ねて表示する背景
class SpeedBack : public KdGameObject
{
public:

	SpeedBack() { Setup(); }
	~SpeedBack() override = default;

	// --- 基本サイクル ---
	void PostUpdate() override;		// 加速エリアに触れている間は、アルファを上げる
	void DrawSprite() override;

	// --- 設定 ---
	void SetIsHitSpeedArea(bool flg) { m_isHitSpeedArea = flg; }	// 加速エリアに触れているか
	void Reset();

private:

	// クラス内定数
	struct SpeedBackConsts
	{
		// 画像パス
		static constexpr const char* TexPath = "Asset/Textures/BackGround/SpeedBack/Speedback.png";

		// アルファ関連
		static constexpr float AlphaMin = 0.0f;
		static constexpr float AlphaMax = 0.6f;
		static constexpr float AlphaChangeSpeed = 0.9f;
	};

	void Setup();

	// --- メンバ変数 ---

	// 画像
	std::shared_ptr<KdTexture> m_backTex = nullptr;

	// アルファ
	float m_alpha = 0.0f;

	// 加速エリアに触れているか
	bool m_isHitSpeedArea = false;
};