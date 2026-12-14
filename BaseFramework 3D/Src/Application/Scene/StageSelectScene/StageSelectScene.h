#pragma once
#include "../BaseScene/BaseScene.h"

class StageSelectUIObject;

class StageSelectScene : public BaseScene
{
public:

	StageSelectScene() = default;
	~StageSelectScene() override = default;

	void Init() override;

private:

	void Event() override;

	// 選択されているステージで決定する（選択されていなければ何もしない）
	void DecideStage();

	// --- メンバ変数 ---

	// ステージセレクトUI
	std::weak_ptr<StageSelectUIObject> m_wpUI;

	// フェードイン終了待ち
	bool m_isFadeInEnd = false;

	// 次シーンへの移行待ち
	bool m_isSceneChangeReady = false;

	// 決定したか
	bool m_isStageSelected = false;
};