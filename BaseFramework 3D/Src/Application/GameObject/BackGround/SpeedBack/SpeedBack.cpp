#include "SpeedBack.h"
#include "../../../Const/WindowConsts.h"
#include "../../../Scene/SceneManager.h"

void SpeedBack::PostUpdate()
{
	// gdt取得
	float gameDt = SCENEMGR.GetDeltaGameTime();

	// 触れたなら徐々にalphaを上げる
	// 触れていなければ下げる
	m_alpha += (SpeedBackConsts::AlphaChangeSpeed * gameDt) * (m_isHitSpeedArea ? 1.0f : -1.0f);

	// 補正
	m_alpha = std::clamp(m_alpha, SpeedBackConsts::AlphaMin, SpeedBackConsts::AlphaMax);
}

void SpeedBack::DrawSprite()
{
	// 画像が無いならリターン
	if (!m_backTex)return;

	// 描画
	Math::Rectangle rect = Math::Rectangle(0, 0, WindowSizeConsts::WindowWidth, WindowSizeConsts::WindowHeight);
	Math::Color color = Math::Color(1.0f, 1.0f, 1.0f, m_alpha);
	KdShaderManager::Instance().m_spriteShader.DrawTex(m_backTex, 0, 0, &rect, &color);
}

void SpeedBack::Init()
{
	// ロード
	m_backTex = std::make_shared<KdTexture>();
	m_backTex->Load(SpeedBackConsts::TexPath);
}
