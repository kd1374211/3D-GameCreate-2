#pragma once
#include "../EffectBase.h"

class PinHit : public EffectBase
{
public:

	PinHit();
	~PinHit() override = default;

	// --- 基本サイクル ---
	void DrawEffect() override {}
	void DrawBright() override;

	// セット後に行う処理（パーティクルの召喚）
	void PostSetInit() override;

private:

	// クラス内定数
	struct PinHitConsts
	{
		// パーティクル召喚数
		static constexpr int HitParticleSpawnMin = 5;
		static constexpr int HitParticleSpawnMax = 15;

		// パーティクルの速度
		static constexpr float HitParticleSpeedMin = 1.5f;
		static constexpr float HitParticleSpeedMax = 5.0f;

		// パーティクルスケール
		static constexpr int HitParticleScaleRandNum = 3;
		static constexpr float HitParticleScale[HitParticleScaleRandNum] = { 0.5f, 0.75f, 1.0f };

		// 明るさのランダム範囲（0.1 単位）
		static constexpr int BrightnessMin = 3;
		static constexpr int BrightnessMax = 7;
	};

	// --- メンバ変数 ---

	// 明るさ（エフェクトごとにランダム）
	float m_brightness = 1.0f;
};