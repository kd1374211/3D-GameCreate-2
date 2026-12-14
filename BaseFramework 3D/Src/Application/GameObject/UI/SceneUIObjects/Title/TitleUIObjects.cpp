#include "TitleUIObjects.h"

// UI・シーン
#include "../../Button/Button.h"
#include "../../../../Scene/SceneManager.h"

// ============================================================
// 基本サイクル
// ============================================================

void TitleUIObject::DrawSprite()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// タイトルロゴ画像
	const Math::Vector2 texSize = Math::Vector2(static_cast<float>(m_titleLogoTex->GetWidth()), static_cast<float>(m_titleLogoTex->GetHeight()));
	spriteShader.DrawTex(m_titleLogoTex, TitleUIConsts::LogoDrawPos.x, TitleUIConsts::LogoDrawPos.y, texSize.x, texSize.y);

	// 操作ガイド
	SceneUIHelper::DrawGuide(m_mouseIconTex_Select, SceneUIHelper::SceneUIConsts::SelectGuideIconPos,
		FontTypeConst::Title_Guide, SceneUIHelper::SceneUIConsts::SelectGuideTextPos, ": 決定");
}

// ============================================================
// 初期化
// ============================================================

void TitleUIObject::Setup()
{
	// 画像ロード
	m_titleLogoTex = SceneUIHelper::LoadTex(TitleUIConsts::TitleLogoPath);
	m_mouseIconTex_Select = SceneUIHelper::LoadGuideTex(MouseTexturesConsts::MouseAndKeyTexType::Mouse_LeftClick);

	// スタートボタン生成
	const std::shared_ptr<Button> startButton = std::make_shared<Button>();
	startButton->SetDrawPos(TitleUIConsts::StartButtonPos);
	startButton->SetDrawScale(TitleUIConsts::StartButtonScale);
	startButton->SetButtonText("START");
	startButton->SetOnClickFlag(&m_isStartButtonPressed);
	SCENEMGR.AddObject(startButton);
}