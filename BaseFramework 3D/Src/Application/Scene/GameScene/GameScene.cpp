#include "GameScene.h"
#include "../SceneManager.h"
#include "../../main.h"

#include "../../Const/DeviceAndKey.h"
#include "../../StageManager/StageManager.h"
#include "../../GameObject/Camera/TPSCamera/TPSCamera.h"
#include "../../GameObject/Camera/LookingDownCamera/LookingDownCamera.h"
#include "../../GameObject/BowlingBall/BowlingBall.h"
#include "../../Component/CharaHandler/CharaHandler.h"
#include "../../GameObject/UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../../FadeManager/FadeManager.h"
#include "../../GameObject/Camera/CameraManager.h"
#include "../../Component/PinHandler/PinHandler.h"
#include "../../Component/ScoreHandler/ScoreHandler.h"
#include "../../UserSave/UserSaveManager.h"
#include "../../Cursor/CursorManager.h"
#include "../../GameObject/Effect/EffectManager.h"
#include "../../Sound/SoundManager.h"
#include "../../Component/ThrowFlowHandler/ThrowFlowHandler.h"
#include "../../GameObject/Camera/FreeCamera/FreeCamera.h"

void GameScene::Event()
{
	//シーンステート分岐
	switch (m_currentSceneState)
	{
	case SceneState::Waiting:
		UpdateWaiting();
		break;
	case SceneState::Playing:
		UpdatePlaying();
		break;
	case SceneState::CheckAndClean:
		UpdateCheckAndClean();
		break;
	case SceneState::MiddleResult:
		UpdateMiddleResult();
		break;
	case SceneState::End:
		UpdateEnd();
		break;
	}
}

void GameScene::PostJoltEvent()
{
	// ★エディットモード中は処理しない
	if (STAGEMGR.IsEditMode()) return;

	// ★Playing中かつ余韻カウントダウンに入る前だけ、物理ステップ単位で投球フローを進行
	if (m_currentSceneState == SceneState::Playing && !m_isRollEndWaiting)
	{
		if (m_cThrowFlowHandler)
		{
			m_cThrowFlowHandler->FixedUpdate();
		}
	}
}

void GameScene::SetUpLane()
{
	// ステージ生成
	STAGEMGR.BuildStage(m_cScoreHandler->GetCurrentFrame());

	// カメラのピボットをプレイヤーに合わせる
	if (std::shared_ptr<TPSCamera> spGameCam = std::dynamic_pointer_cast<TPSCamera>(CAMERAMGR.GetCamera(CameraType::Game_Normal).lock()))
	{
		spGameCam->SetPivotToCurrentTarget();
	}

	// Accumulateリセット
	SCENEMGR.ResetAccumulator();
}

void GameScene::Reset()
{
	// 各フラグと値を初期化
	m_isThrowStartTextEnd = false;
	m_isFadeInEnd = false;
	m_isSceneChangeReady = false;
	m_isRollEndWaiting = false;
	m_isFrameChangeReady = false;

	m_countdownTimer = 0.0f;

	// ★投球フローハンドラーを Idle 状態にリセット
	if (m_cThrowFlowHandler)
	{
		m_cThrowFlowHandler->Reset();
	}
}

void GameScene::UpdateWaiting()
{
	// フェードの終了を確認してPlayingに移行
	if (m_isFadeInEnd)
	{
		// 投球開始テキスト召喚
		if (const auto spUI = m_wpUI.lock())
		{
			spUI->SpawnThrowStartText(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow(), &m_isThrowStartTextEnd);
		}

		m_currentSceneState = SceneState::Playing;
	}
}

void GameScene::UpdatePlaying()
{
	// 投球開始テキストの消滅確認
	if (m_isThrowStartTextEnd)
	{
		// ★ReadyThrow() の代わりに投球フローを開始（Ready 状態にして入力有効化）
		if (m_cThrowFlowHandler)
		{
			m_cThrowFlowHandler->BeginThrow();
		}

		// 次呼ばれないように
		m_isThrowStartTextEnd = false;
	}

	// デバッグ用
	if (GetAsyncKeyState(VK_TAB) & 0x8000)
	{
		if (!STAGEMGR.IsEditMode())
		{
			// ゲームをスキップ
			m_cScoreHandler->EndCurrentGame(true);

			// ステート更新
			m_currentSceneState = SceneState::CheckAndClean;

			// リターン
			return;
		}
	}

	// DEBUG
	for (int i = BowlingSystemConsts::StartFrame; i <= BowlingSystemConsts::LastFrame; i++)
	{
		// そのフレーム番号に変更
		if (GetAsyncKeyState('0' + i) & 0x8000 && GetAsyncKeyState(VK_SPACE) & 0x8000)
		{
			// 1～9はその番号・0は10番目に
			if (i == BowlingSystemConsts::StartFrame)
			{
				m_cScoreHandler->SetCurrentFrame(BowlingSystemConsts::LastFrame);
			}
			else
			{
				m_cScoreHandler->SetCurrentFrame(i - 1);
			}

			// デバッグでフレームを強制切り替えした際もフローをリセットしておく
			Reset();

			// セットアップしなおし
			// フェードイン召喚
			FADEMGR.StartFadeIn(&m_isFadeInEnd);

			// 新しいレーンを生成
			SetUpLane();

			// 待機ステートに移行
			m_currentSceneState = SceneState::Waiting;

			// マウス固定を再開
			CURSOR.LockCursor();

			// カーソル非表示
			CURSOR.SetIsShowCursor(false);

			// エフェクト全削除
			EFFECTMGR.ClearActiveEffect();

			// ガイドモード変更
			if (const auto& spUI = m_wpUI.lock())
			{
				spUI->ChangeGuideMode(MouseGuideMode::Default);

				// 表示用番号変更
				spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());
			}

			// 撤退
			return;
		}
	}

	// ゲーム内時間
	float gameDt = SCENEMGR.GetDeltaGameTime();

	// カウントダウン終了後EndRolling移行
	if (m_isRollEndWaiting)
	{
		m_countdownTimer -= gameDt;
		if (m_countdownTimer < 0.0f)
		{
			// 投球終了処理
			EndRolling();
			// ステート更新
			m_currentSceneState = SceneState::CheckAndClean;
			// リターン
			return;
		}
	}
	else if (m_cThrowFlowHandler)
	{
		// ★右クリックで強制終了（ThrowFlowHandler が Rolling 中のときのみ有効）
		if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_RBUTTON)))
		{
			m_cThrowFlowHandler->ForceFinish();
		}

		// ★PostJoltEvent() 側で投球終了が確定していたら、余韻カウントダウンへ移行
		if (m_cThrowFlowHandler->IsFinished())
		{
			// 投球終了待ちフラグ
			m_isRollEndWaiting = true;

			// カウントダウン設定（ストライク・スペア終了か通常終了かで時間を分岐）
			m_countdownTimer = m_cThrowFlowHandler->IsStrikeFinish()
				? GameSceneConsts::CountDownOnRollEnd_Strike
				: GameSceneConsts::CountDownOnRollEnd;

			// DEBUG
			// 実際の結果をログ出力
			KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Main Throw Results\n");
			KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Total Steps : %d\n", m_cThrowFlowHandler->GetTotalThrowSteps());
			KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "All Pins Fallen : %d\n", m_cThrowFlowHandler->IsStrikeFinish());
			if (auto spBall = m_cCharaHandler->GetPlayerBall())
			{
				KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PlayerPos : %.2f, %.2f, %.2f\n", spBall->GetPos().x, spBall->GetPos().y, spBall->GetPos().z);
			}
			KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PinFallen : %d\n", m_cPinHandler->GetFallenPinCount());
		}
	}
}

void GameScene::UpdateCheckAndClean()
{
	// リセット（内部で m_cThrowFlowHandler->Reset() も呼ばれる）
	Reset();

	// UIのリザルトが消滅するまで待機
	if (const auto& spUI = m_wpUI.lock())
	{
		if (!spUI->GetIsThrowRecordTextActive())
		{
			// 現在は次への確認だけ
			switch (m_cScoreHandler->GetNextAction())
			{
			case NextActions::NextThrow:
				// 同じレーンの再配置
				STAGEMGR.RespawnStageObjects(m_cScoreHandler->GetCurrentFrame());
				// 投球開始テキスト召喚
				spUI->SpawnThrowStartText(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow(), &m_isThrowStartTextEnd);
				m_currentSceneState = SceneState::Playing;
				// ガイドモード変更
				spUI->ChangeGuideMode(MouseGuideMode::Default);
				// 表示用番号変更
				spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());
				// エフェクト全削除
				EFFECTMGR.ClearActiveEffect();
				break;
			case NextActions::NextFrame:
				// 中間リザルト召喚
				spUI->SpawnMiddleResult();
				// 中間リザルト確認に移行
				m_currentSceneState = SceneState::MiddleResult;
				// カーソル固定を解除
				CURSOR.UnlockCursor();
				// カーソル表示
				CURSOR.SetIsShowCursor(true);
				// ガイド変更
				spUI->ChangeGuideMode(MouseGuideMode::MidResult);
				break;
			case NextActions::BonusThrow:
				// 未定
				STAGEMGR.BonusStage(m_cScoreHandler->GetCurrentFrame());
				// 投球開始テキスト召喚
				spUI->SpawnThrowStartText(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow(), &m_isThrowStartTextEnd);
				m_currentSceneState = SceneState::Playing;
				// 表示用番号変更
				spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());
				// エフェクト全削除
				EFFECTMGR.ClearActiveEffect();
				// ガイドモード変更
				spUI->ChangeGuideMode(MouseGuideMode::Default);
				break;
			case NextActions::GameEnd:
				// リザルトを作成しシーンマネージャーに送る
				ScoreDatas::GameResult result;
				m_cScoreHandler->CreateGameResult(result);
				SCENEMGR.SetGameResult(result);
				// リザルト移行準備
				m_currentSceneState = SceneState::End;
				m_countdownTimer = GameSceneConsts::CountDownOnFinish;
				// 終了演出召喚
				spUI->SpawnStageFinishText();
				// 効果音も召喚
				SOUNDMGR.Play(SoundType::SE_Finish);
				break;
			}
		}
	}
}

void GameScene::UpdateMiddleResult()
{
	// フェードアウトが終了したら
	if (m_isFrameChangeReady)
	{
		// フェードイン召喚
		FADEMGR.StartFadeIn(&m_isFadeInEnd);

		// 新しいレーンを生成
		SetUpLane();

		// 待機ステートに移行
		m_currentSceneState = SceneState::Waiting;

		// マウス固定を再開
		CURSOR.LockCursor();

		// カーソル非表示
		CURSOR.SetIsShowCursor(false);

		// エフェクト全削除
		EFFECTMGR.ClearActiveEffect();

		// ガイドモード変更
		if (const auto& spUI = m_wpUI.lock())
		{
			spUI->ChangeGuideMode(MouseGuideMode::Default);

			// 表示用番号変更
			spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());
		}

		// 撤退
		return;
	}

	// 中間リザルト終了を確認してフェードアウト召喚
	if (auto spUI = m_wpUI.lock())
	{
		// 終了したらフェードアウトを呼ぶ
		if (!spUI->GetIsMiddleResultActive())
		{
			FADEMGR.StartFadeOut(&m_isFrameChangeReady);
		}
	}
}

void GameScene::UpdateEnd()
{
	//リザルト移行
	if (m_isSceneChangeReady)
	{
		SceneManager::Instance().SetNextScene
		(
			SceneManager::SceneType::Result
		);

		// エフェクト全削除
		EFFECTMGR.ClearActiveEffect();

		// 停止
		SOUNDMGR.Stop(SoundType::BGM_Ingame);

		return;
	}

	//デルタタイム取得
	float dt = Application::Instance().GetDeltaTime();

	//時間経過
	m_countdownTimer -= dt;

	//暗転
	if (m_countdownTimer < 0.0f)
	{
		FADEMGR.StartFadeOut(&m_isSceneChangeReady);
	}
}

void GameScene::EndRolling()
{
	// 倒れたピン数を取得
	int fallenPins = m_cPinHandler->GetFallenPinCount();

	// これより後にピンが倒れたフラグを拾わないように通知
	m_cPinHandler->SetIsCheckFallen(false);

	// スコア通知＆マーク受け取り
	FrameMark mark = m_cScoreHandler->RecordThrow(fallenPins);

	// 受け取った情報をUIに渡しながらスポーン
	if (!m_wpUI.expired())
	{
		m_wpUI.lock()->SpawnThrowResultText(fallenPins, mark);
	}

	// ストライクかスペア
	if (mark == FrameMark::Strike || mark == FrameMark::Spare)
	{
		// 四角召喚
		EFFECTMGR.SpawnEffect(Math::Vector3::Zero, Math::Vector3::Zero, 0.0f, EffectType::Confetti);

		// 効果音
		SOUNDMGR.Play(SoundType::SE_Throw_AllPinFallen);
	}
	// ミス
	else if (fallenPins == 0)
	{
		// 効果音
		SOUNDMGR.Play(SoundType::SE_Throw_Miss);
	}
	// 通常
	else
	{
		// 効果音
		SOUNDMGR.Play(SoundType::SE_Throw_Normal);
	}

	// ハンドラー経由でプレイヤーの終了時処理を呼ぶ
	m_cCharaHandler->EndThrow();
}

void GameScene::Init()
{
	// カーソル固定(&リセット)
	CURSOR.LockCursor();
	// カーソル非表示
	CURSOR.SetIsShowCursor(false);

	// スコアハンドラー生成
	m_cScoreHandler = std::make_shared<ScoreHandler>();
	m_cScoreHandler->Init();

	// ピンハンドラー生成
	m_cPinHandler = std::make_shared<PinHandler>();
	m_cPinHandler->Init();

	// キャラハンドラー生成
	m_cCharaHandler = std::make_shared<CharaHandler>();
	m_cCharaHandler->Init();

	// ★投球フローハンドラー生成（ThrowEndChecker から差し替え）
	m_cThrowFlowHandler = std::make_shared<ThrowFlowHandler>();
	m_cThrowFlowHandler->Init();

	// ★ハンドラーを設定
	m_cThrowFlowHandler->RegistCharaHandler(m_cCharaHandler);
	m_cThrowFlowHandler->RegistPinHandler(m_cPinHandler);

	// ボールの投球実行直前コールバックにログ開始処理を登録 
	if (const auto& spBall = m_cCharaHandler->GetPlayerBall()) 
	{ 
		std::weak_ptr<ThrowFlowHandler> wpFlow = m_cThrowFlowHandler; 
		spBall->SetOnThrowExecuted([wpFlow]() 
			{ 
				if (const auto spFlow = wpFlow.lock()) 
				{ 
					spFlow->OnThrowExecuted(); 
				} 
			}); 
	} 

	// ステージマネージャーにハンドラー設定
	STAGEMGR.RegistPinHandler(m_cPinHandler);
	STAGEMGR.RegistCharaHandler(m_cCharaHandler);

	//カメラ生成
	std::shared_ptr<TPSCamera> camera = std::make_shared<TPSCamera>();
	camera->Init();
	// 見下ろしカメラも生成
	std::shared_ptr<LookingDownCamera> ldCamera = std::make_shared<LookingDownCamera>();
	ldCamera->Init();
	// フリーカメラ生成
	std::shared_ptr<FreeCamera> freeCamera = std::make_shared<FreeCamera>();
	freeCamera->Init();

	//追加
	AddObject(camera);
	AddObject(ldCamera);
	AddObject(freeCamera);

	//マネージャーに追加
	CAMERAMGR.SetCamera(CameraType::Game_Normal, camera);
	CAMERAMGR.SetCamera(CameraType::Game_LookingDown, ldCamera);
	CAMERAMGR.SetCamera(CameraType::Game_FreeCam, freeCamera);

	// 通常カメラをメインに設定
	CAMERAMGR.SetDefaultCamera(CameraType::Game_Normal);

	//ステージ番号
	int stageNumber = SCENEMGR.GetStageNo();

	//ステージデータ読み込み（ステージ番号取得）
	if (!STAGEMGR.LoadStage(stageNumber))
	{
		// 失敗時の処理
	}
	// ピンプール用意
	STAGEMGR.CreatePinPool();
	// 空の生成
	STAGEMGR.BuildSky();

	//リンク
	camera->SetTarget(m_cCharaHandler->GetPlayerBall());
	m_cCharaHandler->GetPlayerBall()->SetCamera(camera);

	// レーン生成
	SetUpLane();

	//UI
	std::shared_ptr<GameUIObjects> UIObj = std::make_shared<GameUIObjects>();
	m_wpUI = UIObj;
	UIObj->RegistScoreHandler(m_cScoreHandler);
	AddObject(UIObj);
	// プレイヤーに設定
	m_cCharaHandler->GetPlayerBall()->SetGameUI(UIObj);

	//フェードイン
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	//一応ゲームスピードリセット	
	SCENEMGR.SetGameSpeed(1.0f);

	// デバッグ用
	KdDebugGUI::Instance().RegistScoreHandler(m_cScoreHandler);

	// 再生
	SOUNDMGR.Play(SoundType::BGM_Ingame);
}