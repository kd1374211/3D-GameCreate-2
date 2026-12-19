#pragma once
#include "../EffectBase.h"

class Smoke : public EffectBase
{
public:

	Smoke() : EffectBase(EffectType::Smoke) { m_isBillboard = true; }
	~Smoke() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawEffect() override;

private:

	// クラス内定数
	struct SmokeConsts
	{
		static constexpr float MoveSpeedY = 0.1f;
	};
};