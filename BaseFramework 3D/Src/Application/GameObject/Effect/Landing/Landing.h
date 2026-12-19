#pragma once
#include "../EffectBase.h"

// 壁との接触・着地担当
class Landing : public EffectBase
{
public:

	Landing() : EffectBase(EffectType::LandingAndWallHit) {}
	~Landing() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawEffect() override;

private:

	// クラス内定数
	struct LandingConsts
	{
		// 透明化速度
		static constexpr float AlphaChangeSpeed = -0.9f;
	};
};