#pragma once
#include "../SceneUIHelper.h"

class Button;

class ResultUIObject : public KdGameObject
{
public:

	ResultUIObject() { Setup(); }
	~ResultUIObject() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawSprite() override;

	// --- 設定 ---
	void SetGameResult(const ScoreDatas::GameResult& result) { m_gameResult = result; }	// スコア保持
	void SetIsNewRecord(bool flg) { m_isNewRecord = flg; }								// 記録更新か

	// --- 確認 ---
	bool IsButtonPressed() const { return m_isButtonPressed; }	// ボタンが押されたか

private:

	// Result内の仮定義
	struct ResultUIConsts
	{
		// ウィンドウ本体
		static constexpr float WindowExpandSpeed = 4.0f;
		static constexpr Math::Vector2 WindowSize = Math::Vector2(480.0f, 280.0f);
		static constexpr Math::Color WindowBackColor = Math::Color(0.0f, 0.0f, 0.0f, 0.95f);

		// テキスト
		static constexpr Math::Vector2 ResultTopTextPos = Math::Vector2(0.0f, 230.0f);
		static constexpr Math::Vector2 StageNameTextPos = Math::Vector2(0.0f, 160.0f);
		static constexpr Math::Vector2 NewRecordTextPos = Math::Vector2(0.0f, 60.0f);

		// スコア表の配置
		static constexpr SceneUIHelper::ScoreBoardLayout ScoreLayout =
		{
			20.0f,		// フレーム番号のY
			-20.0f,		// 投球スコアのY
			-100.0f,	// フレームスコアのY
			-360.0f,	// フレーム番号・フレームスコアのXスタート
			-377.5f,	// 投球スコアのXスタート
			80.0f,		// 1フレームごとのずれX
			35.0f,		// 1投ごとのずれX
			17.5f		// 最終フレームのずれX
		};

		// ボタン
		static constexpr Math::Vector2 ButtonScale = Math::Vector2(2.5f, 2.5f);
		static constexpr Math::Vector2 ButtonPosOfs = Math::Vector2(0.0f, -200.0f);
	};

	void Setup();

	// --- メンバ変数 ---

	// ウィンドウ
	float m_windowSizeMulti = 0.0f;
	SceneUIHelper::WindowCanvas m_canvas;

	// スコア保持用
	ScoreDatas::GameResult m_gameResult;

	// 新記録フラグ
	bool m_isNewRecord = false;

	// ボタン
	std::shared_ptr<Button> m_spButton = nullptr;

	// ボタンを押したことを確認するためのフラグ
	bool m_isButtonPressed = false;

	// マウスアイコン
	std::shared_ptr<KdTexture> m_mouseIconTex_Select = nullptr;
};