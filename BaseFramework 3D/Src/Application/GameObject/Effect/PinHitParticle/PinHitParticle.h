#pragma once
#include "../EffectBase.h"

struct ParticleData
{
	// 色画像
	enum ColorType { Yellow, Orange, Number };
	ColorType m_type = ColorType::Yellow;

	// 速度
	Math::Vector3 m_moveSpeed = Math::Vector3::Zero;
};

class PinHitParticle : public EffectBase
{
public:

	PinHitParticle();
	~PinHitParticle() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawEffect() override {}
	void DrawBright() override;

	// --- 設定 ---
	void SetParticleData(const ParticleData& data) { m_ptData = data; }

private:

	// クラス内定数
	struct PinHitParticleConsts
	{
		// 透明化速度
		static constexpr float AlphaChangeSpeed = -0.9f;

		// 明るさのランダム範囲（0.1 単位）
		static constexpr int BrightnessMin = 3;
		static constexpr int BrightnessMax = 7;
	};

	// --- メンバ変数 ---

	// パーティクルデータ
	ParticleData m_ptData = {};

	// 明るさ（粒ごとにランダム）
	float m_brightness = 1.0f;
};