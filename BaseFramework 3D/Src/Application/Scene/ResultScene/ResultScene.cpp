#include "ResultScene.h"
#include "../SceneManager.h"
#include "../../GameObject/UI/SceneUIObjects/Result/ResultUIObjects.h"
#include "../../StageManager/StageManager.h"
#include "../../Const/BowlingSystemConst.h"

#include "../../GameObject/Camera/StageViewCamera/StageViewCamera.h"
#include "../../FadeManager/FadeManager.h"
#include "../../GameObject/Camera/CameraManager.h"
#include "../../Cursor/CursorManager.h"
#include "../../Sound/SoundManager.h"
#include "../../UserSave/UserSaveManager.h"

void ResultScene::Init()
{
	//背景ステージ読み込み
	STAGEMGR.LoadStage(SCENEMGR.GetStageNo());
	//背景モードで生成
	STAGEMGR.BuildAllStageObjects(0, StageBuildMode::Background);

	//ステージ確認カメラ
	std::shared_ptr<StageViewCamera> camera = std::make_shared<StageViewCamera>();
	camera->Init();
	camera->SetViewDistance(30.0f);

	//さっき生成した地形をターゲットに
	if (!STAGEMGR.GetTerrain().expired())
	{
		camera->SetTarget(STAGEMGR.GetTerrain().lock());
	}

	//追加
	AddObject(camera);

	//マネージャーに追加
	CAMERAMGR.SetCamera(CameraType::Game_Normal, camera);
	CAMERAMGR.SetDefaultCamera(CameraType::Game_Normal);

	//UI全般
	std::shared_ptr<ResultUIObject> UIObj = std::make_shared<ResultUIObject>();
	AddObject(UIObj);
	m_wpUI = UIObj;

	//ゲーム速度戻す
	SCENEMGR.SetGameSpeed(1.0f);

	//フェードイン
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	// SCENEMGRからリザルトを取得
	ScoreDatas::GameResult result = SCENEMGR.GetGameResult();

	// UIに送信
	UIObj->SetGameResult(result);
	// セーブ確認
	UIObj->SetIsNewRecord(SAVEMGR.UpdateSave(result.m_totalScore));

	// カーソル表示
	CURSOR.SetIsShowCursor(true);
	// カーソル固定解除
	CURSOR.UnlockCursor();

	// 再生
	SOUNDMGR.Play(SoundType::BGM_Result);
}

void ResultScene::Event()
{
	if (m_isSceneChangeReady)
	{
		SceneManager::Instance().SetNextScene
		(
			SceneManager::SceneType::StageSelect
		);

		// 停止
		SOUNDMGR.Stop(SoundType::BGM_Result);

		return;
	}

	// ボタンが押されたことを確認
	if (auto UIObj = m_wpUI.lock())
	{
		if (UIObj->IsButtonPressed())
		{
			if (m_isFadeInEnd)
			{
				FADEMGR.StartFadeOut(&m_isSceneChangeReady);
			}
		}
	}
}
