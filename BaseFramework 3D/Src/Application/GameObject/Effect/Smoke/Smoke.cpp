#include "Smoke.h"

// シーン
#include "../../../Scene/SceneManager.h"

void Smoke::Update()
{
	// 本体のUpdateを呼ぶ
	EffectBase::Update();

	// gdt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// 少し上昇
	m_pos.y += SmokeConsts::MoveSpeedY * gameDt;
}

void Smoke::DrawEffect()
{
	// 消滅済みならストップ
	if (m_isExpired) return;

	// Rect合わせ
	SetUVRect();

	// 描画（煙は、常に深度書き込みを止める）
	DrawPolygonEffect(kWhiteColor, true);
}