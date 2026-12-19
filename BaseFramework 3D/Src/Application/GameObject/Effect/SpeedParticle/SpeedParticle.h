#pragma once
#include "../EffectBase.h"

class SpeedParticle : public EffectBase
{
public:

	SpeedParticle() : EffectBase(EffectType::SpeedParticle) { m_isBillboard = true; }
	~SpeedParticle() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawEffect() override;

private:

	// クラス内定数
	struct SpeedParticleConsts
	{
		// 上昇速度
		static constexpr float MoveSpeedY = 0.2f;

		// 透明化速度
		static constexpr float AlphaChangeSpeed = -0.9f;
	};
};