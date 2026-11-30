#include "GameUIObjects.h"
#include "../../../../StageManager/StageManager.h"
#include "../../../../Const/BowlingSystemConst.h"
#include "../../../../main.h"
#include "../../../../Const/DeviceAndKey.h"
#include "../../../../Component/ScoreHandler/ScoreHandler.h"
#include "../../Button/Button.h"
#include "../../../../Scene/SceneManager.h"
#include "../../../../Const/MouseTexturesConst.h"

void GameUIObjects::Update()
{
	//デルタタイム
	float dt = Application::Instance().GetDeltaTime();

	// DEBUG
	// UI表示オフ
	static bool isUKey = false;
	if (GetAsyncKeyState('U') & 0x8000)
	{
		if (!isUKey)
		{
			m_noUIMode = !m_noUIMode;
		}

		isUKey = true;
	}
	else isUKey = false;

	//流れるテキストアップデート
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

	//ステージ終了テキスト更新
	if (m_isStageFinishTextDraw)
	{
		//拡大
		if (m_windowSize_stageFinish < 1.0f)
		{
			m_windowSize_stageFinish += GameUIConsts::WindowExpandSpeed_StageFinish * dt;
			if (m_windowSize_stageFinish >= 1.0f)m_windowSize_stageFinish = 1.0f;
		}
	}
}

void GameUIObjects::DrawSprite()
{
	// DEBUG
	// UI非表示
	if (m_noUIMode)return;

	// フレーム・投球番号
	DrawFrameAndThrowNumber();

	//流れテキスト
	if (m_throwStartText.m_isActive)
	{
		Math::Vector2 drawPos = Math::Vector2(m_throwStartText.m_posX, GameUIConsts::ThrowStartTextPosY);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_ThrowStart, drawPos, &kWhiteColor, m_throwStartText.m_text.c_str(),TextAlign::Center);
	}

	// 投球リザルトテキスト
	if (m_isThrowResultTextActive)
	{
		std::shared_ptr<KdTexture> tmpTex = std::make_shared<KdTexture>();

		//レンダー作成
		Math::Vector2 renderBase = Math::Vector2(1280.0f, 720.0f);
		tmpTex->CreateRenderTarget(renderBase.x, renderBase.y);

		//透明塗り
		KdDirect3D::Instance().WorkDevContext()->ClearRenderTargetView(tmpTex->WorkRTView(), Math::Color(0, 0, 0, 0));

		//ターゲット設定
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, tmpTex->WorkRTViewAddress(), tmpTex->WorkDSView());

		// テキスト描画
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_ThrowResult, GameUIConsts::ThrowResultTestPos, &m_throwRecordColor, m_throwRecordText.c_str(), TextAlign::Center);

		//ターゲット戻す
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, KdDirect3D::Instance().WorkBackBuffer()->WorkRTViewAddress(), KdDirect3D::Instance().WorkZBuffer()->WorkDSView());

		//tmpTexをサイズ変えて描画
		Math::Vector2 drawSize = renderBase * m_throwResultTextScale;
		KdShaderManager::Instance().m_spriteShader.DrawTex(tmpTex, 0, 0, drawSize.x, drawSize.y);
	}

	// ガイド
	DrawMouseGuides();

	// 中間リザルトウィンドウ
	if (m_isMiddleResultActive)
	{
		std::shared_ptr<KdTexture> tmpTex = std::make_shared<KdTexture>();

		//レンダー作成
		Math::Vector2 renderBase = Math::Vector2(1280.0f, 720.0f);
		tmpTex->CreateRenderTarget(renderBase.x, renderBase.y);

		//透明塗り
		KdDirect3D::Instance().WorkDevContext()->ClearRenderTargetView(tmpTex->WorkRTView(), Math::Color(0, 0, 0, 0));

		//ターゲット設定
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, tmpTex->WorkRTViewAddress(), tmpTex->WorkDSView());

		// ここに描画
		// ウィンドウ本体
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_ResultWindowFrameTex, 0, 0, 1080, 480);

		// 文字
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Result_PinCount, Math::Vector2(0, 160), &kBlackColor, "中間リザルト", TextAlign::Center);

		// 各スコア
		DrawScoreTexts();

		//ターゲット戻す
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, KdDirect3D::Instance().WorkBackBuffer()->WorkRTViewAddress(), KdDirect3D::Instance().WorkZBuffer()->WorkDSView());

		//tmpTexを位置を変えて描画
		Math::Vector2 drawPos = Math::Vector2(GameUIConsts::MiddleResultPosX, m_middleResultPosY);
		KdShaderManager::Instance().m_spriteShader.DrawTex(tmpTex, drawPos.x, drawPos.y, renderBase.x, renderBase.y);
	}

	// ステージ終了テキスト
	if (m_isStageFinishTextDraw)
	{
		std::shared_ptr<KdTexture> tmpTex = std::make_shared<KdTexture>();

		//レンダー作成
		Math::Vector2 renderBase = Math::Vector2(1280.0f, 720.0f);
		tmpTex->CreateRenderTarget(renderBase.x, renderBase.y);

		//透明塗り
		KdDirect3D::Instance().WorkDevContext()->ClearRenderTargetView(tmpTex->WorkRTView(), Math::Color(0, 0, 0, 0));

		//ターゲット設定
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, tmpTex->WorkRTViewAddress(), tmpTex->WorkDSView());

		// ここに描画
		// ウィンドウ本体
		Math::Color color = Math::Color(0.0f, 0.0f, 0.0f, GameUIConsts::WindowAlpha_StageFinish);
		KdShaderManager::Instance().m_spriteShader.DrawBox(0, 0, GameUIConsts::WindowSize_StageFinish.x, GameUIConsts::WindowSize_StageFinish.y, &color);

		// 文字
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_StageFinish, Math::Vector2(0, 0), &kWhiteColor, "Finish!", TextAlign::Center);

		//ターゲット戻す
		KdDirect3D::Instance().WorkDevContext()->OMSetRenderTargets(1, KdDirect3D::Instance().WorkBackBuffer()->WorkRTViewAddress(), KdDirect3D::Instance().WorkZBuffer()->WorkDSView());

		//tmpTexを位置を変えて描画
		KdShaderManager::Instance().m_spriteShader.DrawTex(tmpTex, 0.0f, 0.0f, renderBase.x, renderBase.y * m_windowSize_stageFinish);
	}
}

void GameUIObjects::SpawnThrowStartText(int frameNo, int throwNo, bool* endCheck)
{
	// 既にあったらリターン
	if (m_throwStartText.m_isActive)return;

	// 初期化
	m_throwStartText.m_activeTime = 0.0f;
	m_throwStartText.m_posX = GameUIConsts::ThrowStartTextStartX;
	m_throwStartText.m_text = "";

	// 引数からテキストを生成
	std::string text = "";
	// まだ仮
	switch (throwNo)
	{
	case 0:
		text = "First Throw";
		break;
	case 1:
		text = "Second Throw";
		break;
	case 2:
		text = "Bonus Throw";
		break;
	default:
		text = "Error";
		break;
	}
	m_throwStartText.m_text = text;

	// 終了確認フラグ設定
	m_throwStartText.m_endChecker = endCheck;

	// アクティブ化
	m_throwStartText.m_isActive = true;
}

void GameUIObjects::SpawnThrowResultText(int fallenPins, FrameMark mark)
{
	// もし出現済みならリターン
	if (m_isThrowResultTextActive)return;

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
		m_throwRecordColor = Math::Color(1.0f, 0.85f, 0.0f, 1.0f);
		break;
	case FrameMark::Spare:
		m_throwRecordText = "Spare!";
		m_throwRecordColor = Math::Color(0.3f, 0.75f, 1.0f, 1.0f);
		break;
	case FrameMark::None:
		// マーク無しの場合は0本かどうかでさらに分岐
		if (fallenPins == 0)
		{
			m_throwRecordText = "Miss...";
			m_throwRecordColor = Math::Color(0.6f, 0.6f, 0.6f, 1.0f);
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
	if (m_isMiddleResultActive)return;

	// 値、フラグリセット
	m_middleResultPosY = GameUIConsts::MiddleResultStartY;
	m_isMiddleResultUp = true;
	m_isMiddleResultUpEnd = false;
	m_isButtonPressed = false;

	// 有効化
	m_isMiddleResultActive = true;

	// ボタン生成
	std::shared_ptr<Button> spButton = std::make_shared<Button>();
	spButton->SetOnClickFlag(&m_isButtonPressed);
	spButton->SetDrawPos(Math::Vector2(GameUIConsts::MiddleResultPosX, m_middleResultPosY) + GameUIConsts::MiddleResultButtonPosOfs);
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

void GameUIObjects::UpdateThrowStartText(float dt)
{
	//未来を見る
	float currentActiveTime = m_throwStartText.m_activeTime;

	//移動距離用意
	float moveDist = 0.0f;

	if (currentActiveTime < GameUIConsts::SlowMoveStartSec)
	{
		float fastMoveTime = std::clamp(dt, 0.0f, GameUIConsts::SlowMoveStartSec - currentActiveTime);
		float slowMoveTime = dt - fastMoveTime;

		//高速
		moveDist += GameUIConsts::MoveSpeedFast * fastMoveTime;
		//低速
		moveDist += GameUIConsts::MoveSpeedSlow * slowMoveTime;

	}
	else if (currentActiveTime < GameUIConsts::SlowMoveEndSec)
	{
		float slowMoveTime = std::clamp(dt, 0.0f, GameUIConsts::SlowMoveEndSec - currentActiveTime);
		float fastMoveTime = dt - slowMoveTime;

		//高速
		moveDist += GameUIConsts::MoveSpeedFast * fastMoveTime;
		//低速
		moveDist += GameUIConsts::MoveSpeedSlow * slowMoveTime;
	}
	else
	{
		moveDist += GameUIConsts::MoveSpeedFast * dt;
	}

	//座標更新
	m_throwStartText.m_posX += moveDist;

	//時間更新
	m_throwStartText.m_activeTime += dt;

	//終了
	if (m_throwStartText.m_activeTime >= GameUIConsts::ThrowStartTextActiveSec)
	{
		*m_throwStartText.m_endChecker = true;
		m_throwStartText.m_isActive = false;
	}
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
		// 上
		// スキップ用
		if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_LBUTTON)))
		{
			m_middleResultPosY = GameUIConsts::MiddleResultEndY;
			m_isMiddleResultUpEnd = true;

			// ボタンを有効化
			if (auto spButton = m_wpButton.lock())
			{
				spButton->SetIsEnable(true);
			}
		}

		// 通常
		if (m_middleResultPosY < GameUIConsts::MiddleResultEndY)
		{
			m_middleResultPosY += GameUIConsts::MiddleResultMoveSpeed * dt;

			// 補正
			if (m_middleResultPosY >= GameUIConsts::MiddleResultEndY)
			{
				m_middleResultPosY = GameUIConsts::MiddleResultEndY;
				m_isMiddleResultUpEnd = true;

				// ボタンを有効化
				if (auto spButton = m_wpButton.lock())
				{
					spButton->SetIsEnable(true);
				}
			}
		}
	}
	else
	{
		// 下
		// 通常
		if (m_middleResultPosY > GameUIConsts::MiddleResultStartY)
		{
			m_middleResultPosY -= GameUIConsts::MiddleResultMoveSpeed * dt;

			// 終了
			if (m_middleResultPosY <= GameUIConsts::MiddleResultStartY)
			{
				m_isMiddleResultActive = false;

				// ボタン破棄
				if (auto spButton = m_wpButton.lock())
				{
					spButton->SetExpire();
				}
			}
		}
	}

	// ボタンの位置を変更
	if (auto spButton = m_wpButton.lock())
	{
		spButton->SetDrawPos(Math::Vector2(GameUIConsts::MiddleResultPosX, m_middleResultPosY) + GameUIConsts::MiddleResultButtonPosOfs);
	}
}

void GameUIObjects::DrawFrameAndThrowNumber()
{
	const auto& scoreHandler = m_wpScoreHandler.lock();
	if (!scoreHandler)return;

	// 背景用意
	Math::Color frameColor = Math::Color(0.0f, 0.0f, 0.0f, 0.9f);
	KdShaderManager::Instance().m_spriteShader.DrawBox(-450.0f, 290.0f, 190.0f, 70.0f, &frameColor, true);

	// フレーム番号表示
	std::string text = "第";
	if (m_currentFrame_top == BowlingSystemConsts::LastFrame)
	{
		text += "　　";
	}
	else
	{
		text += "　";
	}
	text += "フレーム";
	std::string text_colored = "　" + std::to_string(m_currentFrame_top + 1) + "　　　　";
	Math::Color textColor = kGreenColor;
	KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_TopFrameNo, GameUIConsts::FrameNumberDrawPos, &kWhiteColor, text.c_str(), TextAlign::Center);
	KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_TopFrameNo, GameUIConsts::FrameNumberDrawPos, &textColor, text_colored.c_str(), TextAlign::Center);

	// 投球番号表示
	text = "";
	text_colored = "";
	textColor = kBlackColor;

	if (m_currentThrow_top == 2)
	{
		text = "　　　　投球";
		text_colored = "ボーナス　　";
		textColor = Math::Color(1.0f, 1.0f, 0.2f, 1.0f);
	}
	else
	{
		text = "第　投球";
		text_colored = "　" + std::to_string(m_currentThrow_top + 1) + "　　";
		textColor = kGreenColor;
	}

	KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_TopThrowNo, GameUIConsts::ThrowNumberDrawPos, &kWhiteColor, text.c_str(), TextAlign::Center);
	KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_TopThrowNo, GameUIConsts::ThrowNumberDrawPos, &textColor, text_colored.c_str(), TextAlign::Center);
}

void GameUIObjects::DrawScoreTexts()
{
	// スコアハンドラー取得
	auto spScoreHandler = m_wpScoreHandler.lock();

	// 無かったらリターン
	if (!spScoreHandler)return;

	// リザルトデータ取得
	ScoreDatas::GameResult result;
	spScoreHandler->CreateGameResult(result);

	// 各フレームごとに
	for (const auto& data : result.m_frameResult)
	{
		int frameNumber = data.m_frameNumber;
		int throwNumber = 0;

		// フレーム番号表示
		std::string frameNumText = std::to_string(frameNumber + 1);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_MiddleResultFrameNo, Math::Vector2(GameUIConsts::FrameNumberDrawStartPosX + frameNumber * GameUIConsts::MiddleResultTextDrawPosDiffX_Frame + (frameNumber == BowlingSystemConsts::LastFrame ? GameUIConsts::DrawPosDiff_LastFrame : 0), GameUIConsts::FrameNumberDrawPosY), &kBlackColor, frameNumText.c_str(), TextAlign::Center);

		// 投球スコア表示
		for (const auto& throwRec : data.m_throwRecord)
		{
			// スコア取得
			KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_MiddleResultThrowRecord, Math::Vector2(GameUIConsts::ThrowRecordDrawStartPosX + frameNumber * GameUIConsts::MiddleResultTextDrawPosDiffX_Frame + throwNumber * GameUIConsts::ThrowRecordDrawPosDiffX_Throw, GameUIConsts::ThrowRecordDrawPosY), &kBlackColor, throwRec.c_str(), TextAlign::Center);

			// ずらすためのカウント
			throwNumber++;
		}
		
		// フレームスコア表示
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_MiddleResultFrameScore, Math::Vector2(GameUIConsts::FrameScoreDrawStartPosX + frameNumber * GameUIConsts::MiddleResultTextDrawPosDiffX_Frame + (frameNumber == BowlingSystemConsts::LastFrame ? GameUIConsts::DrawPosDiff_LastFrame : 0), GameUIConsts::FrameScoreDrawPosY), &kBlackColor, data.m_totalScore.c_str(), TextAlign::Center);
	}
}

void GameUIObjects::DrawMouseGuides()
{
	// ガイドモードを確認
	switch (m_guideMode)
	{
	// 通常時
	case MouseGuideMode::Default:
		// 投球準備
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_HoldAndSelect, GameUIConsts::GuideIconPos_Default_Hold.x, GameUIConsts::GuideIconPos_Default_Hold.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_Default_Hold, &kWhiteColor, ": 投球準備", TextAlign::Right);
		// カメラ移動
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_CamRotate, GameUIConsts::GuideIconPos_Default_CamMove.x, GameUIConsts::GuideIconPos_Default_CamMove.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_Default_CamMove, &kWhiteColor, ": 方向決め", TextAlign::Right);
		// 見下ろしモード
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_Default_StartFreeCam.x, GameUIConsts::GuideIconPos_Default_StartFreeCam.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_Default_StartFreeCam, &kWhiteColor, ": フリーカメラ", TextAlign::Right);
		break;
	// フリーカメラ時
	case MouseGuideMode::FreeCam:
		// カメラ回転
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_CamRotate_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamRotate.x, GameUIConsts::GuideIconPos_FreeCam_FreeCamRotate.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_FreeCam_FreeCamRotate, &kWhiteColor, ": 視点移動", TextAlign::Right);
		// カメラ移動上下
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamMoveUpDown.x, GameUIConsts::GuideIconPos_FreeCam_FreeCamMoveUpDown.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_FreeCam_FreeCamMoveUpDown, &kWhiteColor, ": 上昇・下降", TextAlign::Right);
		// カメラ移動
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_CamMove_FreeCam, GameUIConsts::GuideIconPos_FreeCam_FreeCamMove.x, GameUIConsts::GuideIconPos_FreeCam_FreeCamMove.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_FreeCam_FreeCamMove, &kWhiteColor, ": カメラ移動", TextAlign::Right);
		// 戻る
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_FreeCam_EndFreeCam.x, GameUIConsts::GuideIconPos_FreeCam_EndFreeCam.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_FreeCam_EndFreeCam, &kWhiteColor, ": 戻る", TextAlign::Right);
		break;
	// 投球準備時
	case MouseGuideMode::ReadyThrow:
		// キャンセル
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_Cancel, GameUIConsts::GuideIconPos_Ready_Cancel.x, GameUIConsts::GuideIconPos_Ready_Cancel.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_Ready_Cancel, &kWhiteColor, ": キャンセル", TextAlign::Right);
		// 投球
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_Throw, GameUIConsts::GuideIconPos_Ready_Throw.x, GameUIConsts::GuideIconPos_Ready_Throw.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_Ready_Throw, &kWhiteColor, ": 投球", TextAlign::Right);
		break;
	// 投球後
	case MouseGuideMode::AfterThrow:
		// スキップ
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_SkipAndFreeCam, GameUIConsts::GuideIconPos_AfterThrow_Skip.x, GameUIConsts::GuideIconPos_AfterThrow_Skip.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_AfterThrow_Skip, &kWhiteColor, ": 終了", TextAlign::Right);
		// カメラ移動
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_CamRotate, GameUIConsts::GuideIconPos_AfterThrow_CamMove.x, GameUIConsts::GuideIconPos_AfterThrow_CamMove.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_AfterThrow_CamMove, &kWhiteColor, ": カメラ移動", TextAlign::Right);
		break;
	// 中間リザルト
	case MouseGuideMode::MidResult:
		// 決定
		KdShaderManager::Instance().m_spriteShader.DrawTex(m_mouseAndKeyGuideTex_HoldAndSelect, GameUIConsts::GuideIconPos_MidResult_Select.x, GameUIConsts::GuideIconPos_MidResult_Select.y);
		KdShaderManager::Instance().m_spriteShader.DrawFont(FontTypeConst::Game_Guide, GameUIConsts::GuideTextPos_MidResult_Select, &kWhiteColor, ": 決定", TextAlign::Right);
		break;
	}
}

void GameUIObjects::Init()
{
	// 画像
	m_pinTex = std::make_shared<KdTexture>();
	m_pinTex->Load("Asset/Textures/UI/SceneUI/PinIcon.png");

	m_ResultWindowFrameTex = std::make_shared<KdTexture>();
	m_ResultWindowFrameTex->Load("Asset/Textures/UI/SceneUI/ResultWindowFrame.png");

	m_mouseAndKeyGuideTex_CursorMove = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_CursorMove->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_Move));

	m_mouseAndKeyGuideTex_CamRotate = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_CamRotate->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_Move_Horizonal));

	m_mouseAndKeyGuideTex_CamMove_FreeCam = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_CamMove_FreeCam->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Key_WASD));

	m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_CamMoveUpDown_FreeCam->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Key_SpaceAndCtrl));

	m_mouseAndKeyGuideTex_CamRotate_FreeCam = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_CamRotate_FreeCam->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_Move));

	m_mouseAndKeyGuideTex_HoldAndSelect = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_HoldAndSelect->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_LeftClick));

	m_mouseAndKeyGuideTex_Throw = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_Throw->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_UpAndRightClickRelease));

	m_mouseAndKeyGuideTex_SkipAndFreeCam = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_SkipAndFreeCam->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_RightClick));

	m_mouseAndKeyGuideTex_Cancel = std::make_shared<KdTexture>();
	m_mouseAndKeyGuideTex_Cancel->Load(GetMouseAndKeyTexPath(MouseTexturesConsts::MouseAndKeyTexType::Mouse_LeftClickRelease));
}
