#pragma once

class SpeedBack :public KdGameObject
{
public:

	SpeedBack() { Init(); }
	~SpeedBack()override {}
	
	// 更新
	void PostUpdate()override;
	// 描画
	void DrawSprite()override;

	// 触れたかのフラグ管理
	void SetIsHitSpeedArea(bool flg) { m_isHitSpeedArea = flg; }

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

	// 初期化
	void Init()override;

	// 画像
	std::shared_ptr<KdTexture> m_backTex = nullptr;

	// アルファ
	float m_alpha = 0.0f;

	// 加速エリア
	bool m_isHitSpeedArea = false;
};