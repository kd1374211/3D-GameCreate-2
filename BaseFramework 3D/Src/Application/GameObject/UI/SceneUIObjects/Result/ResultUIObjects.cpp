#include "ResultUIObjects.h"

// 定数
#include "../../../../main.h"

// ステージ・UI
#include "../../../../StageManager/StageManager.h"
#include "../../Button/Button.h"

// ============================================================
// 基本サイクル
// ============================================================

void ResultUIObject::Update()
{
	// デルタタイム
	const float dt = Application::Instance().GetDeltaTime();

	// ウィンドウ拡大
	if (m_windowSizeMulti < 1.0f)
	{
		m_windowSizeMulti += ResultUIConsts::WindowExpandSpeed * dt;

		// 最大サイズになったらボタンを有効化
		if (m_windowSizeMulti >= 1.0f)
		{
			m_windowSizeMulti = 1.0f;

			m_spButton->SetIsEnable(true);
		}
	}

	// ボタン更新
	m_spButton->Update();
}

void ResultUIObject::DrawSprite()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// ウィンドウ用のキャンバスに描画
	m_canvas.Begin();
	{
		// ウィンドウ背景
		spriteShader.DrawBox(0, 0, ResultUIConsts::WindowSize.x, ResultUIConsts::WindowSize.y, &ResultUIConsts::WindowBackColor);

		// リザルト
		spriteShader.DrawFont(FontTypeConst::Result_ResultTop, ResultUIConsts::ResultTopTextPos, &kWhiteColor, "リザルト", TextAlign::Center);

		// ステージ名（ステージ情報がある場合だけ）
		if (const StageInfo* info = STAGEMGR.GetStageInfo())
		{
			spriteShader.DrawFont(FontTypeConst::Result_StageName, ResultUIConsts::StageNameTextPos, &kWhiteColor, info->m_stageName.c_str(), TextAlign::Center);
		}

		// 新記録
		if (m_isNewRecord)
		{
			spriteShader.DrawFont(FontTypeConst::Result_NewRecord, ResultUIConsts::NewRecordTextPos, &kGreenColor, "New Record!!", TextAlign::Center);
		}

		// スコア表
		SceneUIHelper::DrawScoreBoard(m_gameResult, ResultUIConsts::ScoreLayout, kWhiteColor);

		// ボタンも、ウィンドウの一部として一緒に描画する
		m_spButton->DrawSprite();
	}
	m_canvas.End();

	// キャンバスを縦に拡大して描画
	const float drawSizeY = WindowSizeConsts::WindowSize.y * m_windowSizeMulti;
	spriteShader.DrawTex(m_canvas.GetTex(), 0, 0, WindowSizeConsts::WindowSize.x, drawSizeY);

	// 操作ガイド
	SceneUIHelper::DrawGuide(m_mouseIconTex_Select, SceneUIHelper::SceneUIConsts::SelectGuideIconPos,
		FontTypeConst::Result_Guide, SceneUIHelper::SceneUIConsts::SelectGuideTextPos, ": 選択");
}

// ============================================================
// 初期化
// ============================================================

void ResultUIObject::Setup()
{
	// ボタン生成(今回はマネージャーに追加しない)
	m_spButton = std::make_shared<Button>();
	m_spButton->SetButtonText("戻る");
	m_spButton->SetOnClickFlag(&m_isButtonPressed);
	m_spButton->SetIsEnable(false);	// 初期状態では無効化
	m_spButton->SetDrawScale(ResultUIConsts::ButtonScale);
	m_spButton->SetDrawPos(ResultUIConsts::ButtonPosOfs);

	// 画像
	m_mouseIconTex_Select = SceneUIHelper::LoadGuideTex(MouseTexturesConsts::MouseAndKeyTexType::Mouse_LeftClick);
}