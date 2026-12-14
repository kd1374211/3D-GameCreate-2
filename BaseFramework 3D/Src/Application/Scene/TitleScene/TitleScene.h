#pragma once
#include "../BaseScene/BaseScene.h"

class TitleUIObject;

class TitleScene : public BaseScene
{
public:

	TitleScene() = default;
	~TitleScene() override = default;

	void Init() override;

private:

	// クラス内定数
	struct TitleSceneConsts
	{
		static constexpr float StageViewDistance = 30.0f;	// 背景ステージを見るカメラの距離
	};

	void Event() override;

	// ランダムに選んだ背景ステージを、背景モードで生成する
	void BuildRandomBackStage();

	// --- メンバ変数 ---

	// シーン移行検知
	bool m_isSceneChangeReady = false;

	// UIの弱参照
	std::weak_ptr<TitleUIObject> m_wpUI;
};