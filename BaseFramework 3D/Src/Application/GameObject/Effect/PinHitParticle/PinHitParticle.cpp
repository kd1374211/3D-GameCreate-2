#include "PinHitParticle.h"

// シーン
#include "../../../Scene/SceneManager.h"

PinHitParticle::PinHitParticle()
	: EffectBase(EffectType::HitParticle)
{
	m_isBillboard = true;
	m_brightness = KdRandom::GetInt(PinHitParticleConsts::BrightnessMin, PinHitParticleConsts::BrightnessMax) / 10.0f;
}

void PinHitParticle::Update()
{
	// 本体のUpdateを呼ぶ
	EffectBase::Update();

	// gdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 移動
	m_pos += gameDt * m_ptData.m_moveSpeed;

	// アルファ減少
	m_alpha += gameDt * PinHitParticleConsts::AlphaChangeSpeed;
	m_alpha = std::clamp(m_alpha, 0.0f, 1.0f);
}

void PinHitParticle::DrawBright()
{
	// 消滅済みか
	if (m_isExpired) return;

	// UV設定
	m_data.m_polygon->SetUVRect(m_ptData.m_type);

	// 描画
	DrawPolygonEffect(Math::Color(m_brightness, m_brightness, m_brightness, m_alpha), m_alpha < EffectBaseConsts::ZWriteDisableAlpha);
}