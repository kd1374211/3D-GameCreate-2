#include "GameScene.h"
#include "../SceneManager.h"

// 定数
#include "../../Const/DeviceAndKey.h"
#include "../../Const/DebugKeyEnable.h"
#include "../../Const/BowlingSystemConst.h"

// 物理・リプレイ
#include "../../Physics/PhysicsReplay/PhysicsReplayController.h"

// ステージ・カメラ
#include "../../StageManager/StageManager.h"
#include "../../GameObject/Camera/CameraManager.h"
#include "../../GameObject/Camera/TPSCamera/TPSCamera.h"
#include "../../GameObject/Camera/LookingDownCamera/LookingDownCamera.h"
#include "../../GameObject/Camera/FreeCamera/FreeCamera.h"

// ゲームオブジェクト・ハンドラー
#include "../../GameObject/BowlingBall/BowlingBall.h"
#include "../../Component/CharaHandler/CharaHandler.h"
#include "../../Component/PinHandler/PinHandler.h"
#include "../../Component/ScoreHandler/ScoreHandler.h"
#include "../../Component/ThrowFlowHandler/ThrowFlowHandler.h"

// UI・エフェクト・サウンド
#include "../../GameObject/UI/SceneUIObjects/Game/GameUIObjects.h"
#include "../../GameObject/Effect/EffectManager.h"
#include "../../Sound/SoundManager.h"

// ============================================================
// 初期化
// ============================================================

void GameScene::Init()
{
	// カーソル固定(&リセット)・非表示
	UsePlayCursor();

	// ハンドラー・カメラの生成
	CreateHandlers();
	const std::shared_ptr<TPSCamera> camera = CreateCameras();

	// ステージデータ読み込み（ステージ番号取得）
	const int stageNumber = SCENEMGR.GetStageNo();
	if (!STAGEMGR.LoadStage(stageNumber))
	{
		KdDebugGUI::Instance().AddLog(LogSheet::System, "GameScene: Failed to load the stage data (stage %d).\n", stageNumber);
	}

	// ピンプール用意
	STAGEMGR.CreatePinPool();

	// 空の生成
	STAGEMGR.BuildSky();

	// カメラとプレイヤーをリンク
	LinkCameraToPlayer(camera);

	// レーン生成
	SetUpLane();

	// UI
	CreateUI();

	// フェードイン
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	// 一応ゲームスピード・物理スピードリセット
	SCENEMGR.SetGameSpeed(1.0f);
	SCENEMGR.SetPhysicsSpeed(PhysicsConsts::BasePhysicSpeed);

	// DEBUG
	KdDebugGUI::Instance().RegistScoreHandler(m_cScoreHandler);

	// 再生
	SOUNDMGR.Play(SoundType::BGM_Ingame);
}

void GameScene::CreateHandlers()
{
	// スコアハンドラー生成
	m_cScoreHandler = std::make_shared<ScoreHandler>();
	m_cScoreHandler->Init();

	// ピンハンドラー生成
	m_cPinHandler = std::make_shared<PinHandler>();
	m_cPinHandler->Init();

	// キャラハンドラー生成
	m_cCharaHandler = std::make_shared<CharaHandler>();
	m_cCharaHandler->Init();

	// 投球フローハンドラー生成
	m_cThrowFlowHandler = std::make_shared<ThrowFlowHandler>();
	m_cThrowFlowHandler->Init();

	// ハンドラーを設定
	m_cThrowFlowHandler->RegistCharaHandler(m_cCharaHandler);
	m_cThrowFlowHandler->RegistPinHandler(m_cPinHandler);

	// ボールの投球実行直前コールバックにログ開始処理を登録
	if (const auto spBall = m_cCharaHandler->GetPlayerBall())
	{
		const std::weak_ptr<ThrowFlowHandler> wpFlow = m_cThrowFlowHandler;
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
}

std::shared_ptr<TPSCamera> GameScene::CreateCameras()
{
	// カメラ生成
	const std::shared_ptr<TPSCamera> camera = std::make_shared<TPSCamera>();
	camera->Init();

	// 見下ろしカメラも生成
	const std::shared_ptr<LookingDownCamera> ldCamera = std::make_shared<LookingDownCamera>();
	ldCamera->Init();

	// フリーカメラ生成
	const std::shared_ptr<FreeCamera> freeCamera = std::make_shared<FreeCamera>();
	freeCamera->Init();

	// シーンに追加
	AddObject(camera);
	AddObject(ldCamera);
	AddObject(freeCamera);

	// マネージャーに追加
	CAMERAMGR.SetCamera(CameraType::Game_Normal, camera);
	CAMERAMGR.SetCamera(CameraType::Game_LookingDown, ldCamera);
	CAMERAMGR.SetCamera(CameraType::Game_FreeCam, freeCamera);

	// 通常カメラをメインに設定
	CAMERAMGR.SetDefaultCamera(CameraType::Game_Normal);

	return camera;
}

void GameScene::LinkCameraToPlayer(const std::shared_ptr<TPSCamera>& camera)
{
	const auto spBall = m_cCharaHandler->GetPlayerBall();
	if (!spBall) return;

	camera->SetTarget(spBall);
	spBall->SetCamera(camera);
}

void GameScene::CreateUI()
{
	const std::shared_ptr<GameUIObjects> spUI = std::make_shared<GameUIObjects>();
	m_wpUI = spUI;
	spUI->RegistScoreHandler(m_cScoreHandler);
	AddObject(spUI);

	// プレイヤーに設定
	if (const auto spBall = m_cCharaHandler->GetPlayerBall())
	{
		spBall->SetGameUI(spUI);
	}
}

// ============================================================
// イベント
// ============================================================

void GameScene::Event()
{
	// シーンステート分岐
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
	// エディットモード中は処理しない
	if (STAGEMGR.IsEditMode()) return;

	// Playing中かつ余韻カウントダウンに入る前だけ、物理ステップ単位で投球フローを進行
	if (m_currentSceneState != SceneState::Playing || m_isRollEndWaiting || !m_cThrowFlowHandler) return;

	m_cThrowFlowHandler->FixedUpdate();
}

// ============================================================
// レーン・状態の管理
// ============================================================

void GameScene::SetUpLane()
{
	// 記録モードが残っていれば移行終了を予約し、物理速度を通常へ戻す
	RestoreGimmicksAndStopReplay();

	// ステージ生成
	STAGEMGR.BuildStage(m_cScoreHandler->GetCurrentFrame());

	// カメラのピボットをプレイヤーに合わせる
	if (const auto spGameCam = std::dynamic_pointer_cast<TPSCamera>(CAMERAMGR.GetCamera(CameraType::Game_Normal).lock()))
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

	// 投球フローハンドラーを Idle 状態にリセット
	if (m_cThrowFlowHandler)
	{
		m_cThrowFlowHandler->Reset();
	}
}

void GameScene::StartNextLane()
{
	// フェードイン召喚
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	// 新しいレーンを生成
	SetUpLane();

	// 待機ステートに移行
	m_currentSceneState = SceneState::Waiting;

	// マウス固定を再開・カーソル非表示
	UsePlayCursor();

	// エフェクト全削除
	EFFECTMGR.ClearActiveEffect();

	if (const auto spUI = m_wpUI.lock())
	{
		// 紙吹雪を止めて、全部消す
		spUI->StopAndClearConfetti();

		// ガイドモード変更
		spUI->ChangeGuideMode(MouseGuideMode::Default);

		// 表示用番号変更
		spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());
	}
}

void GameScene::StartNextThrow(const std::shared_ptr<GameUIObjects>& spUI)
{
	// 投球開始テキスト召喚
	spUI->SpawnThrowStartText(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow(), &m_isThrowStartTextEnd);
	m_currentSceneState = SceneState::Playing;

	// ガイドモード変更
	spUI->ChangeGuideMode(MouseGuideMode::Default);

	// 表示用番号変更
	spUI->SetTopFrameAndThrow(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow());

	// エフェクト全削除
	EFFECTMGR.ClearActiveEffect();

	// 紙吹雪を止めて、全部消す
	spUI->StopAndClearConfetti();
}

void GameScene::EnterCheckAndClean()
{
	m_currentSceneState = SceneState::CheckAndClean;

	// この状態に入るときに、フラグと投球フロー（内部で m_cThrowFlowHandler->Reset()）を初期化する
	Reset();
}

void GameScene::RestoreGimmicksAndStopReplay()
{
	// まだ記録モード中（再生が終わっていない）なら、移行による終了・復元を予約する
	// （実際の復元・バッファ破棄は PostUpdate 末尾の TryFinishRecording で統一して行う）
	if (REPLAYCONTROL.IsRecordingMode())
	{
		REPLAYCONTROL.RequestTransitionFinish();
	}

	// 物理速度を通常速度へ戻す
	SCENEMGR.SetPhysicsSpeed(PhysicsConsts::BasePhysicSpeed);
}

// ============================================================
// 各ステートの更新
// ============================================================

void GameScene::UpdateWaiting()
{
	// フェードの終了を確認してPlayingに移行
	if (!m_isFadeInEnd) return;

	// 投球開始テキスト召喚
	if (const auto spUI = m_wpUI.lock())
	{
		spUI->SpawnThrowStartText(m_cScoreHandler->GetCurrentFrame(), m_cScoreHandler->GetCurrentThrow(), &m_isThrowStartTextEnd);
	}

	m_currentSceneState = SceneState::Playing;
}

void GameScene::UpdatePlaying()
{
	// 投球開始テキストの消滅確認
	if (m_isThrowStartTextEnd)
	{
		// 投球フローを開始（Ready 状態にして入力有効化）
		if (m_cThrowFlowHandler)
		{
			m_cThrowFlowHandler->BeginThrow();
		}

		// 次呼ばれないように
		m_isThrowStartTextEnd = false;
	}

	// デバッグ入力（ステートが変わったら、このフレームの処理は終わり）
	if (UpdateDebugInput()) return;

	// カウントダウン終了後EndRolling移行
	if (m_isRollEndWaiting)
	{
		m_countdownTimer -= SCENEMGR.GetDeltaGameTime();
		if (m_countdownTimer < 0.0f)
		{
			// 投球終了処理
			EndRolling();

			// ステート更新
			EnterCheckAndClean();
		}
		return;
	}

	if (!m_cThrowFlowHandler) return;

	// 右クリックで強制終了（ThrowFlowHandler が Rolling / Finished のとき有効）
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_RBUTTON)))
	{
		m_cThrowFlowHandler->ForceFinish();
	}

	// 強制終了：現在の PlayStep でピンの状態を確定し、即座に余韻カウントダウンへ移行
	if (m_cThrowFlowHandler->IsForceFinished())
	{
		if (m_cPinHandler && REPLAYCONTROL.IsRecordingMode())
		{
			m_cPinHandler->CaptureResultFromReplay(REPLAYCONTROL.GetPlayStep());
		}

		BeginRollEndCountdown();
		return;
	}

	// 通常終了：再生が追いついたら（または既に記録モードが終了していたら）確定し、余韻カウントダウンへ移行
	if (m_cThrowFlowHandler->IsFinished() && (!REPLAYCONTROL.IsRecordingMode() || REPLAYCONTROL.IsPlayCaughtUp()))
	{
		if (m_cPinHandler && REPLAYCONTROL.IsRecordingMode())
		{
			m_cPinHandler->CaptureResultFromReplay(REPLAYCONTROL.GetPlayStep());
		}

		BeginRollEndCountdown();
	}
}

void GameScene::UpdateCheckAndClean()
{
	// UIのリザルトが消滅するまで待機
	const auto spUI = m_wpUI.lock();
	if (!spUI || spUI->GetIsThrowRecordTextActive()) return;

	// 現在は次への確認だけ
	switch (m_cScoreHandler->GetNextAction())
	{
	case NextActions::NextThrow:
		// 記録モード中なら移行終了を予約し、通常物理速度に戻してから再配置
		RestoreGimmicksAndStopReplay();
		// 同じレーンの再配置
		STAGEMGR.RespawnStageObjects(m_cScoreHandler->GetCurrentFrame());
		// Accumulateリセット
		SCENEMGR.ResetAccumulator();
		StartNextThrow(spUI);
		break;

	case NextActions::NextFrame:
		// 中間リザルト召喚
		spUI->SpawnMiddleResult();

		// 中間リザルト確認に移行
		m_currentSceneState = SceneState::MiddleResult;

		// カーソル固定を解除・カーソル表示
		UseMenuCursor();

		// ガイド変更
		spUI->ChangeGuideMode(MouseGuideMode::MidResult);
		break;

	case NextActions::BonusThrow:
		// 記録モード中なら移行終了を予約し、通常物理速度に戻してからボーナス準備
		RestoreGimmicksAndStopReplay();
		// ボーナスステージの準備
		STAGEMGR.BonusStage(m_cScoreHandler->GetCurrentFrame());
		// Accumulateリセット
		SCENEMGR.ResetAccumulator();
		StartNextThrow(spUI);
		break;

	case NextActions::GameEnd:
	{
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

	default:
		break;
	}
}

void GameScene::UpdateMiddleResult()
{
	// フェードアウトが終了したら、次のレーンへ
	if (m_isFrameChangeReady)
	{
		StartNextLane();
		return;
	}

	// 中間リザルト終了を確認してフェードアウト召喚
	if (const auto spUI = m_wpUI.lock())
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
	// リザルト移行
	if (m_isSceneChangeReady)
	{
		// 記録モードが残っていれば移行終了を予約し、通常速度に戻す
		RestoreGimmicksAndStopReplay();

		SCENEMGR.SetNextScene(SceneManager::SceneType::Result);

		// エフェクト全削除
		EFFECTMGR.ClearActiveEffect();

		// 停止
		SOUNDMGR.Stop(SoundType::BGM_Ingame);

		return;
	}

	// 時間経過
	m_countdownTimer -= SCENEMGR.GetDeltaGameTime();

	// 暗転
	if (m_countdownTimer < 0.0f)
	{
		FADEMGR.StartFadeOut(&m_isSceneChangeReady);
	}
}

// ============================================================
// 投球終了
// ============================================================

void GameScene::BeginRollEndCountdown()
{
	// 投球終了待ちフラグ
	m_isRollEndWaiting = true;

	// カウントダウン設定（ストライク・スペア終了か通常終了かで時間を分岐）
	m_countdownTimer = m_cThrowFlowHandler->IsStrikeFinish()
		? GameSceneConsts::CountDownOnRollEnd_Strike
		: GameSceneConsts::CountDownOnRollEnd;

	// DEBUG
	LogMainThrowResults();
}

void GameScene::EndRolling()
{
	// 倒れたピン数を取得（確定結果があればそちらを参照）
	const int fallenPins = m_cPinHandler->GetFallenPinCount();

	// これより後にピンが倒れたフラグを拾わないように通知
	m_cPinHandler->SetIsCheckFallen(false);

	// スコア通知＆マーク受け取り
	const FrameMark mark = m_cScoreHandler->RecordThrow(fallenPins);

	// 受け取った情報をUIに渡しながらスポーン
	const auto spUI = m_wpUI.lock();
	if (spUI)
	{
		spUI->SpawnThrowResultText(fallenPins, mark);
	}

	if (mark == FrameMark::Strike || mark == FrameMark::Spare)
	{
		// ストライクかスペア：紙吹雪を降らせ始める
		if (spUI)
		{
			spUI->StartConfettiSpawn();
		}

		// 効果音
		SOUNDMGR.Play(SoundType::SE_Throw_AllPinFallen);
	}
	else if (fallenPins == 0)
	{
		// ミス
		SOUNDMGR.Play(SoundType::SE_Throw_Miss);
	}
	else
	{
		// 通常
		SOUNDMGR.Play(SoundType::SE_Throw_Normal);
	}

	// ハンドラー経由でプレイヤーの終了時処理を呼ぶ
	m_cCharaHandler->EndThrow();
}

// ============================================================
// デバッグ
// ============================================================

bool GameScene::UpdateDebugInput()
{
	// デバッグキー有効確認
	if (!DebugKey::IsEnabled())return false;

	// DEBUG
	// ゲームをスキップ
	if ((GetAsyncKeyState(VK_TAB) & 0x8000) && !STAGEMGR.IsEditMode())
	{
		m_cScoreHandler->EndCurrentGame(true);

		// ステート更新
		EnterCheckAndClean();
		return true;
	}

	// DEBUG
	// フレーム番号の強制切り替え（0～9キー + スペース）
	if (!(GetAsyncKeyState(VK_SPACE) & 0x8000)) return false;

	for (int i = BowlingSystemConsts::StartFrame; i <= BowlingSystemConsts::LastFrame; i++)
	{
		if (!(GetAsyncKeyState('0' + i) & 0x8000)) continue;

		// 1～9はその番号・0は10番目に
		m_cScoreHandler->SetCurrentFrame(i == BowlingSystemConsts::StartFrame ? BowlingSystemConsts::LastFrame : i - 1);

		// デバッグでフレームを強制切り替えした際もフローをリセットしておく
		Reset();

		// セットアップしなおし
		StartNextLane();
		return true;
	}

	return false;
}

void GameScene::LogMainThrowResults()
{
	// DEBUG
	// 実際の結果をログ出力
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Main Throw Results\n");
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Total Steps : %d\n", m_cThrowFlowHandler->GetTotalThrowSteps());
	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "All Pins Fallen : %d\n", m_cThrowFlowHandler->IsStrikeFinish());

	if (const auto spBall = m_cCharaHandler->GetPlayerBall())
	{
		KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PlayerPos : %.2f, %.2f, %.2f\n", spBall->GetPos().x, spBall->GetPos().y, spBall->GetPos().z);
	}

	KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PinFallen : %d\n", m_cPinHandler->GetFallenPinCount());
}