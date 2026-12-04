#include "FadeManager.h"

// 定数
#include "../Const/WindowConsts.h"

// アプリケーション
#include "../main.h"

// ============================================================
// 初期化・更新・描画
// ============================================================

void FadeManager::Init()
{
	m_fadeState = FadeState::None;
	m_alpha = 0.0f;
	m_isFade = false;
	m_fadeJustEnded = false;
	m_remoteActiveFlg = nullptr;
}

void FadeManager::Update()
{
	// リセット
	m_fadeJustEnded = false;

	if (m_fadeState == FadeState::None) return;

	const float dt = Application::Instance().GetDeltaTime();
	const bool isFadeOut = (m_fadeState == FadeState::FadeOut);

	// フェードアウトは不透明に、フェードインは透明に向かう
	const float alphaStep = FadeManagerConsts::AlphaChange * dt;
	m_alpha += isFadeOut ? alphaStep : -alphaStep;

	// 範囲を超えたら終了
	if (isFadeOut && m_alpha > 1.0f)
	{
		EndFade(1.0f);
	}
	else if (!isFadeOut && m_alpha < 0.0f)
	{
		EndFade(0.0f);
	}
}

void FadeManager::DrawFade()
{
	const Math::Color color = Math::Color(0, 0, 0, m_alpha);
	KdShaderManager::Instance().m_spriteShader.DrawBox(
		0, 0,
		static_cast<int>(WindowSizeConsts::WindowWidth),
		static_cast<int>(WindowSizeConsts::WindowHeight),
		&color, true);
}

// ============================================================
// フェードイン・アウトの開始
// ============================================================

void FadeManager::StartFadeIn(bool* flg)
{
	StartFade(FadeState::FadeIn, flg);
}

void FadeManager::StartFadeOut(bool* flg)
{
	StartFade(FadeState::FadeOut, flg);
}

// ============================================================
// 内部処理
// ============================================================

void FadeManager::StartFade(FadeState state, bool* flg)
{
	// フェードが終わっていないならリターン
	if (m_isFade) return;

	m_fadeState = state;
	m_isFade = true;

	// 遠隔起動フラグを登録して、フラグをリセット
	m_remoteActiveFlg = flg;
	if (m_remoteActiveFlg)
	{
		*m_remoteActiveFlg = false;
	}
}

void FadeManager::EndFade(float finalAlpha)
{
	m_alpha = finalAlpha;
	m_isFade = false;
	m_fadeState = FadeState::None;
	m_fadeJustEnded = true;

	// 遠隔登録フラグを起動し、登録を解除
	if (m_remoteActiveFlg)
	{
		*m_remoteActiveFlg = true;
		m_remoteActiveFlg = nullptr;
	}
}