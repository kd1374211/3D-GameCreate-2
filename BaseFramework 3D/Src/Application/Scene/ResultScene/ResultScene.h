#pragma once
#include "../BaseScene/BaseScene.h"

class ResultUIObject;

class ResultScene : public BaseScene
{
public:

	ResultScene() = default;
	~ResultScene() override = default;

	void Init() override;

private:

	// クラス内定数
	struct ResultSceneConsts
	{
		static constexpr float StageViewDistance = 30.0f;	// 背景ステージを見るカメラの距離
	};

	void Event() override;

	// --- メンバ変数 ---

	// フェードイン終了フラグ
	bool m_isFadeInEnd = false;

	// シーン移行確認
	bool m_isSceneChangeReady = false;

	// UI
	std::weak_ptr<ResultUIObject> m_wpUI;
};