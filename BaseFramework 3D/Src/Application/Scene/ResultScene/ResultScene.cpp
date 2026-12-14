#include "ResultScene.h"
#include "../SceneManager.h"

// UI・ステージ・サウンド・セーブ
#include "../../GameObject/UI/SceneUIObjects/Result/ResultUIObjects.h"
#include "../../StageManager/StageManager.h"
#include "../../Sound/SoundManager.h"
#include "../../UserSave/UserSaveManager.h"

void ResultScene::Init()
{
	// 背景ステージ読み込み
	const int stageNo = SCENEMGR.GetStageNo();
	if (!STAGEMGR.LoadStage(stageNo))
	{
		KdDebugGUI::Instance().AddLog(LogSheet::System, "ResultScene: Failed to load the background stage (stage %d).\n", stageNo);
	}

	// 背景モードで生成
	STAGEMGR.BuildAllStageObjects(BowlingSystemConsts::StartFrame, StageBuildMode::Background);

	// ステージ確認カメラ（生成した地形をターゲットにする）
	CreateStageViewCamera(ResultSceneConsts::StageViewDistance);

	// UI全般
	const std::shared_ptr<ResultUIObject> spUI = std::make_shared<ResultUIObject>();
	AddObject(spUI);
	m_wpUI = spUI;

	// ゲーム速度戻す
	SCENEMGR.SetGameSpeed(1.0f);

	// フェードイン
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	// SCENEMGRからリザルトを取得してUIに送信し、セーブ確認（ハイスコアか）
	const ScoreDatas::GameResult& result = SCENEMGR.GetGameResult();
	spUI->SetGameResult(result);
	spUI->SetIsNewRecord(SAVEMGR.UpdateSave(result.m_totalScore));

	// カーソル表示・固定解除
	UseMenuCursor();

	// BGM再生
	SOUNDMGR.Play(SoundType::BGM_Result);
}

void ResultScene::Event()
{
	if (m_isSceneChangeReady)
	{
		SCENEMGR.SetNextScene(SceneManager::SceneType::StageSelect);

		// BGM停止
		SOUNDMGR.Stop(SoundType::BGM_Result);

		return;
	}

	// ボタンが押されたことを確認（フェードインが終わっていれば、フェードアウト）
	if (const auto spUI = m_wpUI.lock())
	{
		if (spUI->IsButtonPressed() && m_isFadeInEnd)
		{
			FADEMGR.StartFadeOut(&m_isSceneChangeReady);
		}
	}
}