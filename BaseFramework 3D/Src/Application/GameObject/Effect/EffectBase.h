#pragma once
#include "EffectManager.h"

class EffectBase : public KdGameObject
{
public:

	explicit EffectBase(EffectType type);
	~EffectBase() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void PreDraw() override;
	void DrawEffect() override;

	// --- 設定 ---
	void SetPos(const Math::Vector3& pos) { m_pos = pos; }
	void SetRot(const Math::Vector3& rot) { m_rot = rot; }
	void SetScaleMulti(float scale) { m_scaleMulti = scale; }

	// セット後に行う処理（位置などを設定した後で、派生クラスが何かするとき用）
	virtual void PostSetInit() {}

protected:

	// クラス内定数
	struct EffectBaseConsts
	{
		static constexpr float ZWriteDisableAlpha = 0.9f;	// 透明度がこれ未満なら、深度書き込みを止めて描画する
	};

	// 現在のデータにUVを更新
	void SetUVRect();

	// カメラを向く回転を取得
	Math::Vector3 GetAllRotationToCamera() const;

	// ポリゴンを描画する（isZWriteOff なら、描画の間だけ深度書き込みを止める）
	void DrawPolygonEffect(const Math::Color& color, bool isZWriteOff);

	// --- メンバ変数 ---

	// アニメーションカウント
	float m_animCnt = 0.0f;

	// エフェクト画像データ
	EffectData m_data;

	// 位置・回転・拡縮
	Math::Vector3 m_pos = Math::Vector3::Zero;
	Math::Vector3 m_rot = Math::Vector3::Zero;
	float m_scaleMulti = 1.0f;

	// 透明度
	float m_alpha = 1.0f;

	// カメラを向くように描画するか（回転にカメラの向きを足す）
	bool m_isBillboard = false;
};