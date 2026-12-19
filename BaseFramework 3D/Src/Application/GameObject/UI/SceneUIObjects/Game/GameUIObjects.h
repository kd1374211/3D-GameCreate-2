#pragma once
#include "../SceneUIHelper.h"
#include "Confetti/ConfettiSpawner.h"

class ScoreHandler;
class Button;

// 流れる文字（位置やサイズ固定）
struct MovingText
{
	bool m_isActive = false;		// 有効フラグ
	float m_activeTime = 0.0f;		// 有効時間
	float m_posX = 0.0f;			// X座標
	std::string m_text = "";		// テキスト
	bool* m_endChecker = nullptr;	// 終了を受け取るための変数
};

enum class MouseGuideMode
{
	Default,
	FreeCam,
	ReadyThrow,
	AfterThrow,
	MidResult
};

class GameUIObjects : public KdGameObject
{
public:

	GameUIObjects() { Setup(); }
	~GameUIObjects() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawSprite() override;

	// --- 演出の召喚 ---
	void SpawnThrowStartText(int frameNo, int throwNo, bool* endCheck);	// 投球開始テキスト召喚
	void SpawnThrowResultText(int fallenPins, FrameMark mark);			// 投球終了リザルト演出表示開始
	void SpawnMiddleResult();											// 中間リザルトテキスト召喚
	void SpawnStageFinishText();										// ステージ終了テキスト召喚

	// --- 紙吹雪 ---
	void StartConfettiSpawn() { m_confetti.StartSpawn(); }				// 紙吹雪を降らせ始める
	void StopAndClearConfetti() { m_confetti.StopAndClear(); }			// 紙吹雪を止めて、全部消す

	// --- 演出の確認 ---
	bool GetIsMiddleResultActive() const { return m_isMiddleResultActive; }			// 中間リザルト消滅確認
	bool GetIsThrowRecordTextActive() const { return m_isThrowResultTextActive; }	// 投球終了テキストの消滅確認

	// --- 設定 ---
	void RegistScoreHandler(const std::shared_ptr<ScoreHandler>& spScoreHandler) { m_wpScoreHandler = spScoreHandler; }	// スコアハンドラー登録
	void ChangeGuideMode(MouseGuideMode mode) { m_guideMode = mode; }													// マウスガイド変更用

	// 現在のフレーム・投球番号表示
	void SetTopFrameAndThrow(int frameNo, int throwNo)
	{
		m_currentFrame_top = frameNo;
		m_currentThrow_top = throwNo;
	}

	// DEBUG
	bool GetIsNoUIMode() const { return m_noUIMode; }

private:

	// GameUI内の仮定義
	struct GameUIConsts
	{
		// スタート演出
		static constexpr float ThrowStartTextStartX = -1020.0f;
		static constexpr float ThrowStartTextActiveSec = 0.9f;
		static constexpr float MoveSpeedFast = 5000.0f;
		static constexpr float MoveSpeedSlow = 80.0f;
		static constexpr float SlowMoveStartSec = 0.2f;
		static constexpr float SlowMoveEndSec = 0.7f;
		static constexpr float ThrowStartTextPosY = 0.0f;

		// フレーム・投球番号表示
		static constexpr Math::Vector2 TopInfoBoxPos = Math::Vector2(-450.0f, 290.0f);		// 背景の位置
		static constexpr Math::Vector2 TopInfoBoxSize = Math::Vector2(190.0f, 70.0f);		// 背景のサイズ
		static constexpr Math::Color TopInfoBoxColor = Math::Color(0.0f, 0.0f, 0.0f, 0.9f);	// 背景の色
		static constexpr Math::Vector2 FrameNumberDrawPos = Math::Vector2(-450.0f, 310.0f);	// フレーム番号表示位置
		static constexpr Math::Vector2 ThrowNumberDrawPos = Math::Vector2(-450.0f, 260.0f);	// 投球番号表示位置
		static constexpr int BonusThrowNo = 2;												// ボーナス投球の番号
		static constexpr Math::Color BonusTextColor = Math::Color(1.0f, 1.0f, 0.2f, 1.0f);	// 「ボーナス」の文字色

		// 投球リザルト演出
		static constexpr Math::Vector2 ThrowResultTestPos = Math::Vector2(0.0f, 0.0f);	// テキスト出現位置
		static constexpr float ThrowResultScaleExpandSpeed = 8.0f;						// テキスト拡大速度
		static constexpr float ThrowResultTextMaxScale = 1.0f;							// 最大スケール
		static constexpr float ThrowResultActiveEnd = 2.0f;								// テキスト表示時間
		static constexpr Math::Color StrikeTextColor = Math::Color(1.0f, 0.85f, 0.0f, 1.0f);
		static constexpr Math::Color SpareTextColor = Math::Color(0.3f, 0.75f, 1.0f, 1.0f);
		static constexpr Math::Color MissTextColor = Math::Color(0.6f, 0.6f, 0.6f, 1.0f);

		// 中間リザルト
		static constexpr float MiddleResultPosX = 0.0f;
		static constexpr float MiddleResultStartY = -500.0f;
		static constexpr float MiddleResultEndY = 0.0f;
		static constexpr float MiddleResultMoveSpeed = 1500.0f;
		static constexpr Math::Vector2 MiddleResultWindowSize = Math::Vector2(1080.0f, 480.0f);
		static constexpr Math::Vector2 MiddleResultTitlePos = Math::Vector2(0.0f, 160.0f);

		// 中間リザルトのスコア表の配置
		static constexpr SceneUIHelper::ScoreBoardLayout MiddleResultScoreLayout =
		{
			80.0f,		// フレーム番号のY
			20.0f,		// 投球スコアのY
			-60.0f,		// フレームスコアのY
			-360.0f,	// フレーム番号・フレームスコアのXスタート
			-380.0f,	// 投球スコアのXスタート
			80.0f,		// 1フレームごとのずれX
			40.0f,		// 1投ごとのずれX(1-2-3投目)
			20.0f		// 最終フレームのずれX
		};

		// 中間リザルトボタン
		static constexpr Math::Vector2 MiddleResultButtonPosOfs = Math::Vector2(0.0f, -150.0f);
		static constexpr Math::Vector2 MiddleResultButtonScale = Math::Vector2(2.5f, 2.5f);

		// ステージ終了演出
		static constexpr float WindowExpandSpeed_StageFinish = 10.0f;
		static constexpr Math::Vector2 WindowSize_StageFinish = Math::Vector2(640.0f, 120.0f);
		static constexpr float WindowAlpha_StageFinish = 0.95f;

		// 操作ガイド
		// Default
		static constexpr Math::Vector2 GuideIconPos_Default_StartFreeCam = Math::Vector2(260.0f, -170.0f);
		static constexpr Math::Vector2 GuideTextPos_Default_StartFreeCam = Math::Vector2(620.0f, -170.0f);
		static constexpr Math::Vector2 GuideIconPos_Default_Hold = Math::Vector2(340.0f, -250.0f);
		static constexpr Math::Vector2 GuideTextPos_Default_Hold = Math::Vector2(620.0f, -250.0f);
		static constexpr Math::Vector2 GuideIconPos_Default_CamMove = Math::Vector2(340.0f, -330.0f);
		static constexpr Math::Vector2 GuideTextPos_Default_CamMove = Math::Vector2(620.0f, -330.0f);

		// FreeCam
		static constexpr Math::Vector2 GuideIconPos_FreeCam_FreeCamRotate = Math::Vector2(320.0f, -90.0f);
		static constexpr Math::Vector2 GuideTextPos_FreeCam_FreeCamRotate = Math::Vector2(620.0f, -90.0f);
		static constexpr Math::Vector2 GuideIconPos_FreeCam_FreeCamMoveUpDown = Math::Vector2(320.0f, -170.0f);
		static constexpr Math::Vector2 GuideTextPos_FreeCam_FreeCamMoveUpDown = Math::Vector2(620.0f, -170.0f);
		static constexpr Math::Vector2 GuideIconPos_FreeCam_FreeCamMove = Math::Vector2(320.0f, -250.0f);
		static constexpr Math::Vector2 GuideTextPos_FreeCam_FreeCamMove = Math::Vector2(620.0f, -250.0f);
		static constexpr Math::Vector2 GuideIconPos_FreeCam_EndFreeCam = Math::Vector2(320.0f, -330.0f);
		static constexpr Math::Vector2 GuideTextPos_FreeCam_EndFreeCam = Math::Vector2(620.0f, -330.0f);

		// ReadyThrow
		static constexpr Math::Vector2 GuideIconPos_Ready_Throw = Math::Vector2(340.0f, -170.0f);
		static constexpr Math::Vector2 GuideTextPos_Ready_Throw = Math::Vector2(620.0f, -170.0f);
		static constexpr Math::Vector2 GuideIconPos_Ready_Cancel = Math::Vector2(340.0f, -250.0f);
		static constexpr Math::Vector2 GuideTextPos_Ready_Cancel = Math::Vector2(620.0f, -250.0f);
		static constexpr Math::Vector2 GuideIconPos_Ready_CamLocked = Math::Vector2(340.0f, -330.0f);
		static constexpr Math::Vector2 GuideTextPos_Ready_CamLocked = Math::Vector2(620.0f, -330.0f);

		// AfterThrow
		static constexpr Math::Vector2 GuideIconPos_AfterThrow_Skip = Math::Vector2(340.0f, -250.0f);
		static constexpr Math::Vector2 GuideTextPos_AfterThrow_Skip = Math::Vector2(620.0f, -250.0f);
		static constexpr Math::Vector2 GuideIconPos_AfterThrow_CamMove = Math::Vector2(340.0f, -330.0f);
		static constexpr Math::Vector2 GuideTextPos_AfterThrow_CamMove = Math::Vector2(620.0f, -330.0f);

		// MidResult
		static constexpr Math::Vector2 GuideIconPos_MidResult_Select = Math::Vector2(340.0f, -330.0f);
		static constexpr Math::Vector2 GuideTextPos_MidResult_Select = Math::Vector2(620.0f, -330.0f);
	};

	void Setup();

	// --- 各アップデート ---
	void UpdateDebugInput();
	void UpdateThrowStartText(float dt);
	float CalcThrowStartTextMoveDist(float dt) const;	// このフレームで流れるテキストが進む距離（高速→低速→高速）
	void UpdateThrowResult(float dt);
	void UpdateMiddleResult(float dt);
	void UpdateStageFinishText(float dt);

	// --- 中間リザルト ---
	Math::Vector2 CalcMiddleResultButtonPos() const;	// 中間リザルトのボタンの位置
	void EnableMiddleResultButton();					// 中間リザルトが上まで来たので、ボタンを有効化する

	// --- 描画 ---
	void DrawFrameAndThrowNumber();
	void DrawThrowStartText();
	void DrawThrowResultText();
	void DrawMiddleResult();
	void DrawScoreTexts();
	void DrawStageFinishText();
	void DrawMouseGuides();

	// --- メンバ変数 ---

	// 流れる文字
	MovingText m_throwStartText;

	// 現在の表示用フレーム・投球番号
	int m_currentFrame_top = 0;
	int m_currentThrow_top = 0;

	// 投球リザルト演出用テキスト
	bool m_isThrowResultTextActive = false;
	float m_throwResultTextScale = 0.0f;
	std::string m_throwRecordText = "";
	Math::Color m_throwRecordColor = {};
	float m_throwResultTextActiveTime = 0.0f;

	// 中間リザルト用
	bool m_isMiddleResultActive = false;
	float m_middleResultPosY = GameUIConsts::MiddleResultStartY;
	bool m_isMiddleResultUp = true;
	bool m_isButtonPressed = false;
	std::weak_ptr<Button> m_wpButton;
	std::shared_ptr<KdTexture> m_resultWindowFrameTex = nullptr;

	// ステージ終了演出用
	bool m_isStageFinishTextDraw = false;
	float m_windowSize_stageFinish = 0.0f;

	// 紙吹雪
	ConfettiSpawner m_confetti;

	// スコアハンドラー保持
	std::weak_ptr<ScoreHandler> m_wpScoreHandler;

	// ウィンドウ用のキャンバス（投球リザルト・中間リザルト・ステージ終了で、順番に使い回す）
	SceneUIHelper::WindowCanvas m_canvas;

	// マウスガイド用アイコン
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_CamRotate = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_CamMove_FreeCam = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_CamRotate_FreeCam = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_HoldAndSelect = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_Throw = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_SkipAndFreeCam = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_Cancel = nullptr;
	std::shared_ptr<KdTexture> m_mouseAndKeyGuideTex_CamLocked = nullptr;

	// マウスガイドの状態
	MouseGuideMode m_guideMode = MouseGuideMode::Default;

	// DEBUG
	// UI消しモード
	bool m_noUIMode = false;
	bool m_wasUKeyDown = false;	// 前のフレームで U キーが押されていたか
};