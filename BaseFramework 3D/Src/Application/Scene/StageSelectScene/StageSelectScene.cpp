#include "StageSelectScene.h"
#include "../SceneManager.h"

// UI・定数・サウンド
#include "../../GameObject/UI/SceneUIObjects/StageSelect/StageSelectUIObjects.h"
#include "../../Const/DeviceAndKey.h"
#include "../../Sound/SoundManager.h"

void StageSelectScene::Init()
{
	// UI全般
	const std::shared_ptr<StageSelectUIObject> spUI = std::make_shared<StageSelectUIObject>();
	m_wpUI = spUI;
	AddObject(spUI);

	// フェードイン
	FADEMGR.StartFadeIn(&m_isFadeInEnd);

	// カーソル表示・固定解除
	UseMenuCursor();

	// BGM再生
	SOUNDMGR.Play(SoundType::BGM_Select);
}

void StageSelectScene::Event()
{
	// フェードアウトが終わったら、ゲームシーンへ
	if (m_isSceneChangeReady)
	{
		SCENEMGR.SetNextScene(SceneManager::SceneType::Game);

		// BGM停止
		SOUNDMGR.Stop(SoundType::BGM_Select);

		return;
	}

	// フェードインが終わっていない、またはステージ選択が終わっているなら、入力は受け付けない
	if (!m_isFadeInEnd || m_isStageSelected) return;

	// 押されたことを確認して、決定
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_LBUTTON)))
	{
		DecideStage();
	}
}

void StageSelectScene::DecideStage()
{
	// いずれかのステージが選択状態なことを確認
	const auto spUI = m_wpUI.lock();
	if (!spUI || !spUI->GetIsSelect()) return;

	// 効果音
	SOUNDMGR.Play(SoundType::SE_Decide);

	// ステージ準備
	SCENEMGR.SetStageNo(spUI->GetSelectedStageNo());

	// フェードアウト
	FADEMGR.StartFadeOut(&m_isSceneChangeReady);

	// ステージ選択完了
	m_isStageSelected = true;
}