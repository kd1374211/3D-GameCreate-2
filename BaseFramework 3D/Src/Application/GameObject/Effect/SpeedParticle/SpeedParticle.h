#pragma once
#include "../EffectBase.h"

class SpeedParticle :public EffectBase
{
public:

	SpeedParticle() { Init(); }
	~SpeedParticle()override {}

	void Update()override;
	void PreDraw()override;
	void DrawEffect()override;
	
private:

	// クラス内定数
	struct SpeedParticleConsts
	{
		// 上昇速度
		static constexpr float MoveSpeedY = 0.15f;

		// 透明化速度
		static constexpr float AlphaChangeSpeed = -0.9f;
	};

	void Init()override;

	// 透明度
	float m_alpha = 1.0f;
};