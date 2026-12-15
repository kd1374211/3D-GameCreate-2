#pragma once
#include "../SceneUIObjects/SceneUIHelper.h"

class Button : public KdGameObject
{
public:

	Button() { Setup(); }
	~Button() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawSprite() override;

	// --- 設定 ---
	void SetDrawPos(const Math::Vector2& pos) { m_drawPos = pos; }					// 描画位置セッター
	void SetDrawScale(const Math::Vector2& scale) { m_drawScale = scale; }			// 描画サイズセッター
	void SetOnClickFlag(bool* flg) { m_onClickFlg = flg; }							// ボタンを押したときにオンにするフラグを設定
	void SetButtonText(const std::string& text) { m_buttonText = text; }			// ボタン上のテキストを設定
	void SetIsEnable(bool flg) { m_isEnable = flg; }								// 判定の有効・無効を切り替え

private:

	struct ButtonConsts
	{
		// ボタン押下時の拡大率
		static constexpr float MaxSizeMulti = 1.05f;
		static constexpr float MinSizeMulti = 1.0f;

		// ボタン押下時の拡大率の変化速度
		static constexpr float SizeChangeSpeed = 1.0f;

		// ボタンの基礎サイズ
		static constexpr Math::Vector2 BaseButtonSize = Math::Vector2(128.0f, 32.0f);

		// 画像
		static constexpr const char* ButtonTexPath = "Asset/Textures/UI/Buttons/KariButton.png";
	};

	void Setup();

	// ボタンの当たり判定の、中心からの半分のサイズ
	Math::Vector2 CalcHitHalfSize() const { return ButtonConsts::BaseButtonSize * m_drawScale * 0.5f; }

	// --- メンバ変数 ---

	// ボタンを押したときに遠隔でオンにするフラグ
	bool* m_onClickFlg = nullptr;

	// 描画位置
	Math::Vector2 m_drawPos = Math::Vector2::Zero;

	// 描画サイズ
	Math::Vector2 m_drawScale = Math::Vector2::One;

	// ボタンのテクスチャ
	std::shared_ptr<KdTexture> m_buttonTex = nullptr;

	// ボタン用のキャンバス（ウィンドウ用のキャンバスの中にも描かれるので、専用のものを持つ）
	SceneUIHelper::WindowCanvas m_canvas;

	// ボタンの拡大率
	float m_sizeMulti = ButtonConsts::MinSizeMulti;

	// ボタンにカーソルが乗っているか
	bool m_isCursor = false;

	// ボタン上のテキスト
	std::string m_buttonText = "Button";

	// ボタンが有効か
	bool m_isEnable = true;
};