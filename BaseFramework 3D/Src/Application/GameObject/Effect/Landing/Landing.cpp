#include "Landing.h"

// シーン
#include "../../../Scene/SceneManager.h"

void Landing::Update()
{
	// 本体のUpdateを呼ぶ
	EffectBase::Update();

	// gdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// アルファ減少
	m_alpha += gameDt * LandingConsts::AlphaChangeSpeed;
	m_alpha = std::clamp(m_alpha, 0.0f, 1.0f);
}

void Landing::DrawEffect()
{
	// 消滅済みか
	if (m_isExpired) return;

	// Rect合わせ
	SetUVRect();

	// 描画
	DrawPolygonEffect(Math::Color(1.0f, 1.0f, 1.0f, m_alpha), m_alpha < EffectBaseConsts::ZWriteDisableAlpha);
}