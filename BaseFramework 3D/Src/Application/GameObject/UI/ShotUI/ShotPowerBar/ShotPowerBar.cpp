#include "ShotPowerBar.h"

void ShotPowerBar::DrawSprite()
{
	// 描画オフならリターン
	if (!m_isDraw) return;

	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// フレーム描画
	spriteShader.DrawTex(m_powerBarFrameTex, ShotBarConsts::DrawPos.x, ShotBarConsts::DrawPos.y);

	// パワーに応じて、バーの上側を切り取って描画する（下から伸びるように見せる）
	const float barWidth = static_cast<float>(m_powerBarTex->GetWidth());
	const float barHeight = static_cast<float>(m_powerBarTex->GetHeight());
	const float cutHeight = barHeight * (1.0f - m_drawPower);
	const float drawPosY = ShotBarConsts::DrawPos.y - cutHeight / 2.0f;
	const Math::Vector2 drawSize = Math::Vector2(barWidth, barHeight - cutHeight);
	const Math::Rectangle rec = Math::Rectangle(0, static_cast<long>(cutHeight), static_cast<long>(drawSize.x), static_cast<long>(drawSize.y));

	spriteShader.DrawTex(m_powerBarTex, ShotBarConsts::DrawPos.x, drawPosY, drawSize.x, drawSize.y, &rec);
}

void ShotPowerBar::Setup()
{
	m_powerBarFrameTex = std::make_shared<KdTexture>();
	m_powerBarFrameTex->Load(ShotBarConsts::FrameTexPath);

	m_powerBarTex = std::make_shared<KdTexture>();
	m_powerBarTex->Load(ShotBarConsts::BarTexPath);
}