#include "GameUIObjects.h"

// 定数
#include "../../../../Const/DeviceAndKey.h"
#include "../../../../main.h"
#include "../../../../Const/DebugKeyEnable.h"

// ハンドラー・UI・シーン
#include "../../../../Component/ScoreHandler/ScoreHandler.h"
#include "../../Button/Button.h"
#include "../../../../Scene/SceneManager.h"

namespace
{
	// 投球番号から、開始テキストを決める
	const char* GetThrowStartText(int throwNo)
	{
		switch (throwNo)
		{
		case 0:  return "First Throw";
		case 1:  return "Second Throw";
		case 2:  return "Bonus Throw";
		default: return "Error";
		}
	}
}

// ============================================================
// 基本サイクル
// ============================================================

void GameUIObjects::Update()
{
	// デルタタイム
	const float dt = Application::Instance().GetDeltaTime();

	// DEBUG
	UpdateDebugInput();

	// 流れるテキストアップデート
	if (m_throwStartText.m_isActive)
	{
		UpdateThrowStartText(dt);
	}

	// 投球終了テキスト更新
	if (m_isThrowResultTextActive)
	{
		UpdateThrowResult(dt);
	}

	// 中間リザルト更新
	if (m_isMiddleResultActive)
	{
		UpdateMiddleResult(dt);
	}

	// ステージ終了テキスト更新
	if (m_isStageFinishTextDraw)
	{
		UpdateStageFinishText(dt);
	}

	// 紙吹雪更新
	m_confetti.Update(dt);
}

void GameUIObjects::DrawSprite()
{
	// DEBUG
	// UI非表示
	if (m_noUIMode) return;

	// フレーム・投球番号
	DrawFrameAndThrowNumber();

	// 流れテキスト
	if (m_throwStartText.m_isActive)
	{
		DrawThrowStartText();
	}

	// 投球リザルトテキスト
	if (m_isThrowResultTextActive)
	{
		DrawThrowResultText();
	}

	// ガイド
	DrawMouseGuides();

	// 中間リザルトウィンドウ
	if (m_isMiddleResultActive)
	{
		DrawMiddleResult();
	}

	// ステージ終了テキスト
	if (m_isStageFinishTextDraw)
	{
		DrawStageFinishText();
	}

	// 紙吹雪（一番手前）
	m_confetti.DrawSprite();
}

// ============================================================
// 演出の召喚
// ============================================================

void GameUIObjects::SpawnThrowStartText(int frameNo, int throwNo, bool* endCheck)
{
	// 既にあったらリターン
	if (m_throwStartText.m_isActive) return;

	// 初期化
	m_throwStartText.m_activeTime = 0.0f;
	m_throwStartText.m_posX = GameUIConsts::ThrowStartTextStartX;

	// 引数からテキストを生成
	m_throwStartText.m_text = GetThrowStartText(throwNo);

	// 終了確認フラグ設定
	m_throwStartText.m_endChecker = endCheck;

	// アクティブ化
	m_throwStartText.m_isActive = true;
}

void GameUIObjects::SpawnThrowResultText(int fallenPins, FrameMark mark)
{
	// もし出現済みならリターン
	if (m_isThrowResultTextActive) return;

	// 値初期化
	m_throwResultTextScale = 0.0f;
	m_throwResultTextActiveTime = 0.0f;

	// 受け取ったリザルトをもとにテキスト決定
	m_throwRecordText = "";
	m_throwRecordColor = kWhiteColor;
	switch (mark)
	{
	case FrameMark::Strike:
		m_throwRecordText = "Strike!!";
		m_throwRecordColor = GameUIConsts::StrikeTextColor;
		break;

	case FrameMark::Spare:
		m_throwRecordText = "Spare!";
		m_throwRecordColor = GameUIConsts::SpareTextColor;
		break;

	case FrameMark::None:
		// マーク無しの場合は0本かどうかでさらに分岐
		if (fallenPins == 0)
		{
			m_throwRecordText = "Miss...";
			m_throwRecordColor = GameUIConsts::MissTextColor;
		}
		else
		{
			m_throwRecordText = std::to_string(fallenPins) + " Pins";
			m_throwRecordColor = kWhiteColor;
		}
		break;
	}

	// アクティブ化
	m_isThrowResultTextActive = true;
}

void GameUIObjects::SpawnMiddleResult()
{
	// もし出現済みならリターン
	if (m_isMiddleResultActive) return;

	// 値、フラグリセット
	m_middleResultPosY = GameUIConsts::MiddleResultStartY;
	m_isMiddleResultUp = true;
	m_isButtonPressed = false;

	// 有効化
	m_isMiddleResultActive = true;

	// ボタン生成
	const std::shared_ptr<Button> spButton = std::make_shared<Button>();
	spButton->SetOnClickFlag(&m_isButtonPressed);
	spButton->SetDrawPos(CalcMiddleResultButtonPos());
	spButton->SetDrawScale(GameUIConsts::MiddleResultButtonScale);
	spButton->SetButtonText("次に進む");
	spButton->SetIsEnable(false);	// 初期状態では無効化
	SCENEMGR.AddObject(spButton);
	m_wpButton = spButton;
}

void GameUIObjects::SpawnStageFinishText()
{
	m_isStageFinishTextDraw = true;
	m_windowSize_stageFinish = 0.0f;
}

// ============================================================
// 各アップデート
// ============================================================

void GameUIObjects::UpdateDebugInput()
{
	// 有効確認
	if (!DebugKey::IsEnabled())return;

	// DEBUG
	// Uキーを押した瞬間に、UI表示のオン・オフを切り替える
	const bool isUKeyDown = (GetAsyncKeyState('U') & 0x8000) != 0;
	if (isUKeyDown && !m_wasUKeyDown)
	{
		m_noUIMode = !m_noUIMode;
	}
	m_wasUKeyDown = isUKeyDown;
}

void GameUIObjects::UpdateThrowStartText(float dt)
{
	// 座標更新
	m_throwStartText.m_posX += CalcThrowStartTextMoveDist(dt);

	// 時間更新
	m_throwStartText.m_activeTime += dt;

	// 終了
	if (m_throwStartText.m_activeTime >= GameUIConsts::ThrowStartTextActiveSec)
	{
		if (m_throwStartText.m_endChecker)
		{
			*m_throwStartText.m_endChecker = true;
		}
		m_throwStartText.m_isActive = false;
	}
}

float GameUIObjects::CalcThrowStartTextMoveDist(float dt) const
{
	// 現在の経過時間
	const float currentActiveTime = m_throwStartText.m_activeTime;

	if (currentActiveTime < GameUIConsts::SlowMoveStartSec)
	{
		// 高速の区間（途中で低速に切り替わる）
		const float fastMoveTime = std::clamp(dt, 0.0f, GameUIConsts::SlowMoveStartSec - currentActiveTime);
		const float slowMoveTime = dt - fastMoveTime;

		return GameUIConsts::MoveSpeedFast * fastMoveTime + GameUIConsts::MoveSpeedSlow * slowMoveTime;
	}

	if (currentActiveTime < GameUIConsts::SlowMoveEndSec)
	{
		// 低速の区間（途中で高速に切り替わる）
		const float slowMoveTime = std::clamp(dt, 0.0f, GameUIConsts::SlowMoveEndSec - currentActiveTime);
		const float fastMoveTime = dt - slowMoveTime;

		return GameUIConsts::MoveSpeedFast * fastMoveTime + GameUIConsts::MoveSpeedSlow * slowMoveTime;
	}

	// 最後は高速
	return GameUIConsts::MoveSpeedFast * dt;
}

void GameUIObjects::UpdateThrowResult(float dt)
{
	// 拡大
	if (m_throwResultTextScale < GameUIConsts::ThrowResultTextMaxScale)
	{
		m_throwResultTextScale += GameUIConsts::ThrowResultScaleExpandSpeed * dt;

		// 補正
		if (m_throwResultTextScale >= GameUIConsts::ThrowResultTextMaxScale)
		{
			m_throwResultTextScale = GameUIConsts::ThrowResultTextMaxScale;
		}
	}

	// 時間更新
	m_throwResultTextActiveTime += dt;

	// 終了
	if (m_throwResultTextActiveTime > GameUIConsts::ThrowResultActiveEnd)
	{
		m_isThrowResultTextActive = false;
	}
}

void GameUIObjects::UpdateMiddleResult(float dt)
{
	// リザルト閉じボタンチェック
	if (m_isButtonPressed)
	{
		m_isMiddleResultUp = false;
	}

	// 位置更新
	if (m_isMiddleResultUp)
	{
		// 上へ
		// スキップ用
		if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_LBUTTON)))
		{
			m_middleResultPosY = GameUIConsts::MiddleResultEndY;
			EnableMiddleResultButton();
		}

		// 通常
		if (m_middleResultPosY < GameUIConsts::MiddleResultEndY)
		{
			m_middleResultPosY += GameUIConsts::MiddleResultMoveSpeed * dt;

			// 補正
			if (m_middleResultPosY >= GameUIConsts::MiddleResultEndY)
			{
				m_middleResultPosY = GameUIConsts::MiddleResultEndY;
				EnableMiddleResultButton();
			}
		}
	}
	else
	{
		// 下へ
		if (m_middleResultPosY > GameUIConsts::MiddleResultStartY)
		{
			m_middleResultPosY -= GameUIConsts::MiddleResultMoveSpeed * dt;

			// 終了
			if (m_middleResultPosY <= GameUIConsts::MiddleResultStartY)
			{
				m_isMiddleResultActive = false;

				// ボタン破棄
				if (const auto spButton = m_wpButton.lock())
				{
					spButton->SetExpire();
				}
			}
		}
	}

	// ボタンの位置を変更
	if (const auto spButton = m_wpButton.lock())
	{
		spButton->SetDrawPos(CalcMiddleResultButtonPos());
	}
}

void GameUIObjects::UpdateStageFinishText(float dt)
{
	// 拡大
	if (m_windowSize_stageFinish >= 1.0f) return;

	m_windowSize_stageFinish += GameUIConsts::WindowExpandSpeed_StageFinish * dt;
	if (m_windowSize_stageFinish >= 1.0f)
	{
		m_windowSize_stageFinish = 1.0f;
	}
}

// ============================================================
// 中間リザルト
// ============================================================

Math::Vector2 GameUIObjects::CalcMiddleResultButtonPos() const
{
	return Math::Vector2(GameUIConsts::MiddleResultPosX, m_middleResultPosY) + GameUIConsts::MiddleResultButtonPosOfs;
}

void GameUIObjects::EnableMiddleResultButton()
{
	if (const auto spButton = m_wpButton.lock())
	{
		spButton->SetIsEnable(true);
	}
}

// ============================================================
// 描画
// ============================================================

void GameUIObjects::DrawFrameAndThrowNumber()
{
	// スコアハンドラーが無いなら描画しない
	if (!m_wpScoreHandler.lock()) return;

	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// 背景用意
	spriteShader.DrawBox(GameUIConsts::TopInfoBoxPos.x, GameUIConsts::TopInfoBoxPos.y,
		GameUIConsts::TopInfoBoxSize.x, GameUIConsts::TopInfoBoxSize.y, &GameUIConsts::TopInfoBoxColor, true);

	// フレーム番号表示（番号の部分だけ色を変えるため、同じ位置に2回重ねて描画する）
	std::string text = "第";
	text += (m_currentFrame_top == BowlingSystemConsts::LastFrame) ? "　　" : "　";
	text += "フレーム";
	const std::string textColored = "　" + std::to_string(m_currentFrame_top + 1) + "　　　　";
	Math::Color frameTextColor = kGreenColor;
	spriteShader.DrawFont(FontTypeConst::Game_TopFrameNo, GameUIConsts::FrameNumberDrawPos, &kWhiteColor, text.c_str(), TextAlign::Center);
	spriteShader.DrawFont(FontTypeConst::Game_TopFrameNo, GameUIConsts::FrameNumberDrawPos, &frameTextColor, textColored.c_str(), TextAlign::Center);

	// 投球番号表示（同じく2回重ねて描画する）
	std::string throwText;
	std::string throwTextColored;
	Math::Color throwTextColor;

	if (m_currentThrow_top == GameUIConsts::BonusThrowNo)
	{
		throwText = "　　　　投球";
		throwTextColored = "ボーナス　　";
		throwTextColor = GameUIConsts::BonusTextColor;
	}
	else
	{
		throwText = "第　投球";
		throwTextColored = "　" + std::to_string(m_currentThrow_top + 1) + "　　";
		throwTextColor = kGreenColor;
	}

	spriteShader.DrawFont(FontTypeConst::Game_TopThrowNo, GameUIConsts::ThrowNumberDrawPos, &kWhiteColor, throwText.c_str(), TextAlign::Center);
	spriteShader.DrawFont(FontTypeConst::Game_TopThrowNo, GameUIConsts::ThrowNumberDrawPos, &throwTextColor, throwTextColored.c_str(), TextAlign::Center);
}

void GameUIObjects::DrawThrowStartText()
{
	const Math::Vector2 drawPos = Math::Vector2(m_throwStartText.m_posX, GameUIConsts::ThrowStartTextPosY);
	KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_ThrowStart, drawPos, &kWhiteColor, m_throwStartText.m_text.c_str(), TextAlign::Center);
}

void GameUIObjects::DrawThrowResultText()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// キャンバスにテキスト描画
	m_canvas.Begin();
	spriteShader.DrawFont(FontTypeConst::Game_ThrowResult, GameUIConsts::ThrowResultTestPos, &m_throwRecordColor, m_throwRecordText.c_str(), TextAlign::Center);
	m_canvas.End();

	// キャンバスをサイズ変えて描画
	const Math::Vector2 drawSize = WindowSizeConsts::WindowSize * m_throwResultTextScale;
	spriteShader.DrawTex(m_canvas.GetTex(), 0, 0, drawSize.x, drawSize.y);
}

void GameUIObjects::DrawMiddleResult()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// キャンバスに描画
	m_canvas.Begin();
	{
		// ウィンドウ本体
		spriteShader.DrawTex(m_resultWindowFrameTex, 0, 0, GameUIConsts::MiddleResultWindowSize.x, GameUIConsts::MiddleResultWindowSize.y);

		// 文字
		spriteShader.DrawFont(FontTypeConst::Result_PinCount, GameUIConsts::MiddleResultTitlePos, &kBlackColor, "中間リザルト", TextAlign::Center);

		// 各スコア
		DrawScoreTexts();
	}
	m_canvas.End();

	// キャンバスを位置を変えて描画
	spriteShader.DrawTex(m_canvas.GetTex(), GameUIConsts::MiddleResultPosX, m_middleResultPosY, WindowSizeConsts::WindowSize.x, WindowSizeConsts::WindowSize.y);
}

void GameUIObjects::DrawScoreTexts()
{
	// スコアハンドラー取得（無かったらリターン）
	const auto spScoreHandler = m_wpScoreHandler.lock();
	if (!spScoreHandler) return;

	// リザルトデータ取得
	ScoreDatas::GameResult result;
	spScoreHandler->CreateGameResult(result);

	// スコア表を描画
	SceneUIHelper::DrawScoreBoard(result, GameUIConsts::MiddleResultScoreLayout, kBlackColor);
}

void GameUIObjects::DrawStageFinishText()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// キャンバスに描画
	m_canvas.Begin();
	{
		// ウィンドウ本体
		const Math::Color color = Math::Color(0.0f, 0.0f, 0.0f, GameUIConsts::WindowAlpha_StageFinish);
		spriteShader.DrawBox(0, 0, GameUIConsts::WindowSize_StageFinish.x, GameUIConsts::WindowSize_StageFinish.y, &color);

		// 文字
		spriteShader.DrawFont(FontTypeConst::Game_StageFinish, Math::Vector2(0, 0), &kWhiteColor, "Finish!", TextAlign::Center);
	}
	m_canvas.End();

	// キャンバスを縦に拡大して描画
	spriteShader.DrawTex(m_canvas.GetTex(), 0.0f, 0.0f, WindowSizeConsts::WindowSize.x, WindowSizeConsts::WindowSize.y * m_windowSize_stageFinish);
}

void GameUIObjects::DrawMouseGuides()
{
	// ガイドを1つ描画する（アイコン + 右揃えのテキスト）
	const auto drawGuide = [](const std::shared_ptr<KdTexture>& iconTex, const Math::Vector2& iconPos, const Math::Vector2& textPos, const char* text)
		{
			SceneUIHelper::DrawGuide(iconTex, iconPos, FontTypeConst::Game_Guide, textPos, text);
		};

	// ガイドモードを確認
	switch (m_guideMode)
	{
		// 通常時
	case MouseGuideMode::Default:
		// 見下ろしモード (Y: -170.0f)
		drawGuide(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_Default_StartFreeCam, GameUIConsts::GuideTextPos_Default_StartFreeCam, ": フリーカメラ");
		// 投球準備 (Y: -250.0f)
		drawGuide(m_mouseAndKeyGuideTex_HoldAndSelect, GameUIConsts::GuideIconPos_Default_Hold, GameUIConsts::GuideTextPos_Default_Hold, ": 投球準備");
		// カメラ移動 (Y: -330.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamRotate, GameUIConsts::GuideIconPos_Default_CamMove, GameUIConsts::GuideTextPos_Default_CamMove, ": 方向決め");
		break;

		// フリーカメラ時
	case MouseGuideMode::FreeCam:
		// カメラ回転 (Y: -90.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamRotate_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamRotate, GameUIConsts::GuideTextPos_FreeCam_FreeCamRotate, ": 視点移動");
		// カメラ移動上下 (Y: -170.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamMoveUpDown, GameUIConsts::GuideTextPos_FreeCam_FreeCamMoveUpDown, ": 上昇・下降");
		// カメラ移動 (Y: -250.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamMove_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamMove, GameUIConsts::GuideTextPos_FreeCam_FreeCamMove, ": カメラ移動");
		// 戻る (Y: -330.0f)
		drawGuide(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_FreeCam_EndFreeCam, GameUIConsts::GuideTextPos_FreeCam_EndFreeCam, ": 戻る");
		break;

		// 投球準備時
	case MouseGuideMode::ReadyThrow:
		// 投球 (Y: -170.0f)
		drawGuide(m_mouseAndKeyGuideTex_Throw, GameUIConsts::GuideIconPos_Ready_Throw, GameUIConsts::GuideTextPos_Ready_Throw, ": 投球");
		// キャンセル (Y: -250.0f)
		drawGuide(m_mouseAndKeyGuideTex_Cancel, GameUIConsts::GuideIconPos_Ready_Cancel, GameUIConsts::GuideTextPos_Ready_Cancel, ": キャンセル");
		// カメラロック (Y: -330.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamLocked, GameUIConsts::GuideIconPos_Ready_CamLocked, GameUIConsts::GuideTextPos_Ready_CamLocked, ": ロック中");
		break;

		// 投球後
	case MouseGuideMode::AfterThrow:
		// スキップ (Y: -250.0f)
		drawGuide(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_AfterThrow_Skip, GameUIConsts::GuideTextPos_AfterThrow_Skip, ": 終了");
		// カメラ移動 (Y: -330.0f)
		drawGuide(m_mouseAndKeyGuideTex_CamRotate, GameUIConsts::GuideIconPos_AfterThrow_CamMove, GameUIConsts::GuideTextPos_AfterThrow_CamMove, ": カメラ移動");
		break;

		// 中間リザルト
	case MouseGuideMode::MidResult:
		// 決定 (Y: -330.0f)
		drawGuide(m_mouseAndKeyGuideTex_HoldAndSelect, GameUIConsts::GuideIconPos_MidResult_Select, GameUIConsts::GuideTextPos_MidResult_Select, ": 決定");
		break;
	}
}

// ============================================================
// 初期化
// ============================================================

void GameUIObjects::Setup()
{
	using TexType = MouseTexturesConsts::MouseAndKeyTexType;

	// 画像
	m_resultWindowFrameTex = SceneUIHelper::LoadTex("Asset/Textures/UI/SceneUI/ResultWindowFrame.png");

	m_mouseAndKeyGuideTex_CamRotate = SceneUIHelper::LoadGuideTex(TexType::Mouse_Move_Horizonal);
	m_mouseAndKeyGuideTex_CamMove_FreeCam = SceneUIHelper::LoadGuideTex(TexType::Key_WASD);
	m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam = SceneUIHelper::LoadGuideTex(TexType::Key_SpaceAndCtrl);
	m_mouseAndKeyGuideTex_CamRotate_FreeCam = SceneUIHelper::LoadGuideTex(TexType::Mouse_Move);
	m_mouseAndKeyGuideTex_HoldAndSelect = SceneUIHelper::LoadGuideTex(TexType::Mouse_LeftClick);
	m_mouseAndKeyGuideTex_Throw = SceneUIHelper::LoadGuideTex(TexType::Mouse_UpAndRightClickRelease);
	m_mouseAndKeyGuideTex_SkipAndFreeCam = SceneUIHelper::LoadGuideTex(TexType::Mouse_RightClick);
	m_mouseAndKeyGuideTex_Cancel = SceneUIHelper::LoadGuideTex(TexType::Mouse_LeftClickRelease);
	m_mouseAndKeyGuideTex_CamLocked = SceneUIHelper::LoadGuideTex(TexType::Mouse_Move_Horizonal_Locked);
}