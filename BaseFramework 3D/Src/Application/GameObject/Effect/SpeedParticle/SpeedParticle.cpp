#include "SpeedParticle.h"

// シーン
#include "../../../Scene/SceneManager.h"

void SpeedParticle::Update()
{
	// 本体のUpdateを呼ぶ
	EffectBase::Update();

	// gdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 上昇
	m_pos.y += SpeedParticleConsts::MoveSpeedY * gameDt;

	// アルファ減少
	m_alpha += gameDt * SpeedParticleConsts::AlphaChangeSpeed;

	// 完全に消えたら削除
	if (m_alpha < 0.0f)
	{
		SetExpire();
	}
}

void SpeedParticle::DrawEffect()
{
	// 消滅済みか
	if (m_isExpired) return;

	// Rect合わせ
	SetUVRect();

	// 描画
	DrawPolygonEffect(Math::Color(1.0f, 1.0f, 1.0f, m_alpha), m_alpha < EffectBaseConsts::ZWriteDisableAlpha);
}