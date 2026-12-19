#include "PinHit.h"

// エフェクト
#include "../EffectManager.h"
#include "../PinHitParticle/PinHitParticle.h"

PinHit::PinHit()
	: EffectBase(EffectType::HitImpact)
{
	m_isBillboard = true;
	m_brightness = KdRandom::GetInt(PinHitConsts::BrightnessMin, PinHitConsts::BrightnessMax) / 10.0f;
}

void PinHit::DrawBright()
{
	// 消滅済みか
	if (m_isExpired) return;

	// Rect合わせ
	SetUVRect();

	// 描画
	DrawPolygonEffect(Math::Color(m_brightness, m_brightness, m_brightness, 1.0f), false);
}

void PinHit::PostSetInit()
{
	// ランダムにパーティクル召喚
	const int particleSpawnCnt = KdRandom::GetInt(PinHitConsts::HitParticleSpawnMin, PinHitConsts::HitParticleSpawnMax);
	for (int i = 0; i < particleSpawnCnt; i++)
	{
		// データ
		ParticleData data = {};

		// 速度ランダム
		const float moveSpeed = KdRandom::GetFloat(PinHitConsts::HitParticleSpeedMin, PinHitConsts::HitParticleSpeedMax);

		// 方向ランダム
		Math::Vector3 moveDir = Math::Vector3(KdRandom::GetFloat(-1.0f, 1.0f), KdRandom::GetFloat(-1.0f, 1.0f), KdRandom::GetFloat(-1.0f, 1.0f));
		moveDir.Normalize();

		// 計算後速度
		data.m_moveSpeed = moveDir * moveSpeed;

		// 色ランダム（Number の手前までの値）
		data.m_type = static_cast<ParticleData::ColorType>(KdRandom::GetInt(0, ParticleData::Number - 1));

		// サイズランダム
		const int randIdx = KdRandom::GetInt(1, PinHitConsts::HitParticleScaleRandNum) - 1;
		const float scale = PinHitConsts::HitParticleScale[randIdx];

		// 召喚とインスタンス回収
		const std::shared_ptr<PinHitParticle> particle = std::dynamic_pointer_cast<PinHitParticle>(EFFECTMGR.SpawnEffect(m_pos, m_rot, scale, EffectType::HitParticle));
		if (particle)
		{
			// 他の値を入れる
			particle->SetParticleData(data);
		}
	}
}