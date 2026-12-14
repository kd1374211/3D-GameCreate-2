#include "StageListBox.h"

// カーソル・サウンド・定数
#include "../../../../../Cursor/CursorManager.h"
#include "../../../../../Sound/SoundManager.h"
#include "../../../../../main.h"

// ============================================================
// 基本サイクル
// ============================================================

void StageListBox::Update()
{
	// dt取得
	const float dt = Application::Instance().GetDeltaTime();

	// フラグリセット
	m_wasCursorLastFrame = m_isCursorThisFrame;
	m_isCursorThisFrame = false;

	// カーソル位置を確認
	const Math::Vector2 cursorPos = CURSOR.GetFixedCursorPosVec2();

	// マウス位置が自分の判定内にあるならフラグをtrueに
	if (std::fabs(m_drawPos.x - cursorPos.x) <= (StageListBoxConsts::BoxHitSizeHalf.x * m_sizeMulti) &&
		std::fabs(m_drawPos.y - cursorPos.y) <= (StageListBoxConsts::BoxHitSizeHalf.y * m_sizeMulti))
	{
		// このフレームが最初なら効果音
		if (!m_wasCursorLastFrame)
		{
			SOUNDMGR.Play(SoundType::SE_Cursor);
		}

		m_isCursorThisFrame = true;
	}

	if (m_isCursorThisFrame)
	{
		// カーソルが乗っているなら拡大
		m_sizeMulti = std::min(m_sizeMulti + StageListBoxConsts::SizeChangeSpeed * dt, StageListBoxConsts::OnCursorSizeMultiMax);
	}
	else
	{
		// 載っていないなら縮小
		m_sizeMulti = std::max(m_sizeMulti - StageListBoxConsts::SizeChangeSpeed * dt, StageListBoxConsts::OnCursorSizeMultiMin);
	}
}

void StageListBox::Draw(SceneUIHelper::WindowCanvas& canvas)
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// キャンバスに描画
	canvas.Begin();
	{
		// 先にサムネイル貼り
		if (m_stageThumbTex)
		{
			spriteShader.DrawTex(m_stageThumbTex, 0, 0, StageListBoxConsts::ThumbTexSize.x, StageListBoxConsts::ThumbTexSize.y);
		}

		// 上からフレームを重ねる
		spriteShader.DrawTex(m_stageListFrameTex, 0, 0, StageListBoxConsts::ListBoxTexSize.x, StageListBoxConsts::ListBoxTexSize.y);

		// さらに上からボックスを召喚
		spriteShader.DrawBox(StageListBoxConsts::StageNamePosOfs.x, StageListBoxConsts::StageNamePosOfs.y,
			StageListBoxConsts::StageNameBoxSize.x, StageListBoxConsts::StageNameBoxSize.y, &StageListBoxConsts::StageNameBoxColor, true);

		// ステージ名表示
		spriteShader.DrawFont(FontTypeConst::StageSelect_StageListName, StageListBoxConsts::StageNamePosOfs, &kWhiteColor, m_stageName.c_str(), TextAlign::Center);
	}
	canvas.End();

	// キャンバスをサイズ変えて描画
	const Math::Vector2 drawSize = WindowSizeConsts::WindowSize * m_sizeMulti;
	spriteShader.DrawTex(canvas.GetTex(), m_drawPos.x, m_drawPos.y, drawSize.x, drawSize.y);
}

// ============================================================
// 設定
// ============================================================

void StageListBox::LoadStageThumbPath(const std::string& path)
{
	// サムネイルロード
	m_stageThumbTex = KdAssets::Instance().m_textures.GetData(path);
}

// ============================================================
// 初期化
// ============================================================

void StageListBox::Setup()
{
	// 画像ロード（サムネイルはパスがまだないので、後から LoadStageThumbPath で読み込む）
	m_stageListFrameTex = SceneUIHelper::LoadTex(StageListBoxConsts::ListFramePath);
}