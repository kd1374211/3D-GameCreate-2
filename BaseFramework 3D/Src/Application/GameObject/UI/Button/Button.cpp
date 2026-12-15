#include "Button.h"

// カーソル・定数・サウンド
#include "../../../Cursor/CursorManager.h"
#include "../../../main.h"
#include "../../../Const/DeviceAndKey.h"
#include "../../../Const/WindowConsts.h"
#include "../../../Sound/SoundManager.h"

// ============================================================
// 基本サイクル
// ============================================================

void Button::Update()
{
	// ボタンが有効でないならリターン
	if (!m_isEnable) return;

	// dt取得
	const float dt = Application::Instance().GetDeltaTime();

	// カーソルが自分の判定内にあるか確認
	const Math::Vector2 cursorPos = CURSOR.GetFixedCursorPosVec2();
	const Math::Vector2 hitHalfSize = CalcHitHalfSize();
	const bool isHit = std::fabs(cursorPos.x - m_drawPos.x) < hitHalfSize.x &&
		std::fabs(cursorPos.y - m_drawPos.y) < hitHalfSize.y;

	// もしこのフレームが最初なら効果音
	if (isHit && !m_isCursor)
	{
		SOUNDMGR.Play(SoundType::SE_Cursor);
	}
	m_isCursor = isHit;

	if (m_isCursor)
	{
		// カーソルが乗っているなら拡大
		m_sizeMulti = std::min(m_sizeMulti + ButtonConsts::SizeChangeSpeed * dt, ButtonConsts::MaxSizeMulti);
	}
	else
	{
		// 載っていないなら縮小
		m_sizeMulti = std::max(m_sizeMulti - ButtonConsts::SizeChangeSpeed * dt, ButtonConsts::MinSizeMulti);
	}

	// ボタンが押されたか確認（通知先のフラグが設定されている場合）
	if (m_isCursor && m_onClickFlg && KdInputManager::Instance().IsPress(GetKeyRegistName(VK_LBUTTON)))
	{
		// もしまだ押されていなければ(通知先のフラグがfalseなら)
		if (!*m_onClickFlg)
		{
			// ボタンが押されたことを通知
			*m_onClickFlg = true;

			// 効果音を鳴らす
			SOUNDMGR.Play(SoundType::SE_Decide);
		}
	}
}

void Button::DrawSprite()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// ボタン用のキャンバスに描画（描画先は保存して戻すので、別のキャンバスの中でも使える）
	m_canvas.Begin();
	{
		// ボタン描画
		spriteShader.DrawTex(m_buttonTex, 0, 0);

		// テキスト表示
		spriteShader.DrawFont(FontTypeConst::Other_ButtonText, Math::Vector2::Zero, &kWhiteColor, m_buttonText.c_str(), TextAlign::Center);
	}
	m_canvas.End();

	// キャンバスをサイズ変えて描画
	const Math::Vector2 drawSize = WindowSizeConsts::WindowSize * m_drawScale * m_sizeMulti;
	spriteShader.DrawTex(m_canvas.GetTex(), m_drawPos.x, m_drawPos.y, drawSize.x, drawSize.y);
}

// ============================================================
// 初期化
// ============================================================

void Button::Setup()
{
	// ボタンのテクスチャをロード
	m_buttonTex = SceneUIHelper::LoadTex(ButtonConsts::ButtonTexPath);
}