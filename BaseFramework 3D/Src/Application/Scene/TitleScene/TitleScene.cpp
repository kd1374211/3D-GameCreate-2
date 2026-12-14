#include "TitleScene.h"
#include "../SceneManager.h"

// UI・ステージ・サウンド
#include "../../GameObject/UI/SceneUIObjects/Title/TitleUIObjects.h"
#include "../../StageManager/StageManager.h"
#include "../../Sound/SoundManager.h"

void TitleScene::Init()
{
	// ランダムに背景ステージ読み込み・生成
	BuildRandomBackStage();

	// ステージ確認カメラ（生成した地形をターゲットにする）
	CreateStageViewCamera(TitleSceneConsts::StageViewDistance);

	// UI全般
	const std::shared_ptr<TitleUIObject> spUI = std::make_shared<TitleUIObject>();
	AddObject(spUI);
	m_wpUI = spUI;

	// カーソル表示・固定解除
	UseMenuCursor();

	// BGM再生
	SOUNDMGR.Play(SoundType::BGM_Title);
}

void TitleScene::Event()
{
	// フェードアウト終了チェック(FADEMGRからオンにされる)
	if (m_isSceneChangeReady)
	{
		SCENEMGR.SetNextScene(SceneManager::SceneType::StageSelect);

		// BGM停止
		SOUNDMGR.Stop(SoundType::BGM_Title);

		return;
	}

	// UI経由でスタートボタンが押されたかを確認
	if (const auto spUI = m_wpUI.lock())
	{
		if (spUI->IsStartButtonPressed())
		{
			// フェードアウト
			FADEMGR.StartFadeOut(&m_isSceneChangeReady);
		}
	}
}

void TitleScene::BuildRandomBackStage()
{
	// 読み込むステージをランダムで決定
	const int minStageNo = STAGEMGR.GetMinStageNo();
	const int maxStageNo = STAGEMGR.GetMaxStageNo();
	if (maxStageNo < minStageNo) return;

	const int backStageNo = KdRandom::GetInt(minStageNo, maxStageNo);
	if (!STAGEMGR.LoadStage(backStageNo))
	{
		KdDebugGUI::Instance().AddLog(LogSheet::System, "TitleScene: Failed to load the background stage (stage %d).\n", backStageNo);
		return;
	}

	// 実際にあるレーンの中から、ランダムに選ぶ
	const int laneCount = static_cast<int>(STAGEMGR.WorkStageData().m_stageLaneData.size());
	if (laneCount <= 0) return;

	const int laneNumber = KdRandom::GetInt(BowlingSystemConsts::StartFrame, laneCount - 1);

	// 背景モードで生成
	STAGEMGR.BuildAllStageObjects(laneNumber, StageBuildMode::Background);
}