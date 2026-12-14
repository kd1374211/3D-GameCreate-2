#include "StageSelectUIObjects.h"

// ステージ・セーブ・シーン
#include "../../../../StageManager/StageManager.h"
#include "../../../../UserSave/UserSaveManager.h"
#include "../../../../Scene/SceneManager.h"

// ステージリスト
#include "StageListBox/StageListBox.h"

// ============================================================
// 基本サイクル
// ============================================================

void StageSelectUIObject::Update()
{
	// カーソルフラグリセット
	m_isCursorOnAnyStage = false;

	// 各ステージリストの更新を呼ぶ
	for (const auto& list : m_spList)
	{
		// 更新
		list->Update();

		// カーソルが無いなら次へ
		if (!list->GetIsCursor()) continue;

		// 現在選択中のステージが変更されたかの確認
		if (m_selectStageNo != list->GetStageNo())
		{
			// 選択中ステージの更新
			m_selectStageNo = list->GetStageNo();

			// サムネイル更新
			ChangeThumbTex();
		}

		// カーソルがあることを確認
		m_isCursorOnAnyStage = true;
	}
}

void StageSelectUIObject::DrawSprite()
{
	auto& spriteShader = KdShaderManager::Instance().m_spriteShader;

	// 情報取得
	const StageInfo* stageInfo = STAGEMGR.GetStageInfo(m_selectStageNo);
	const auto* stageSave = SAVEMGR.GetUserSave(m_selectStageNo);

	// 黒背景
	spriteShader.DrawBox(0, 0, static_cast<int>(WindowSizeConsts::WindowWidth), static_cast<int>(WindowSizeConsts::WindowHeight), &kBlackColor, true);

	// 現在選択中のステージの情報
	// ウィンドウ
	spriteShader.DrawTex(m_stageInfoFrameTex, StageSelectUIConsts::DetailWindowPos.x, StageSelectUIConsts::DetailWindowPos.y, StageSelectUIConsts::DetailWindowSize.x, StageSelectUIConsts::DetailWindowSize.y, nullptr);

	// サムネイル
	if (m_stageThumbTex)
	{
		spriteShader.DrawTex(m_stageThumbTex, StageSelectUIConsts::ThumbnailPos.x, StageSelectUIConsts::ThumbnailPos.y, StageSelectUIConsts::ThumbnailSize.x, StageSelectUIConsts::ThumbnailSize.y, nullptr);
	}

	// ステージ名
	if (stageInfo)
	{
		spriteShader.DrawFont(FontTypeConst::StageSelect_StageName, StageSelectUIConsts::StageNamePos, &kWhiteColor, stageInfo->m_stageName.c_str(), TextAlign::Center);
	}

	// 最高スコア
	if (stageSave)
	{
		const std::string bestScoreText = "最高スコア : " + std::to_string(stageSave->m_bestScore);
		spriteShader.DrawFont(FontTypeConst::StageSelect_BestScore, StageSelectUIConsts::BestScoreTextPos, &kWhiteColor, bestScoreText.c_str(), TextAlign::Center);
	}

	// 操作キーヘルプ
	spriteShader.DrawFont(FontTypeConst::StageSelect_Guide, StageSelectUIConsts::MouseGuideTextPos, &kWhiteColor, StageSelectUIConsts::MouseGuideText, TextAlign::Center);

	// アイコン
	spriteShader.DrawTex(m_mouseGuideTex_Move, StageSelectUIConsts::MouseGuideIconPos_Move.x, StageSelectUIConsts::MouseGuideIconPos_Move.y);
	spriteShader.DrawTex(m_mouseGuideTex_Select, StageSelectUIConsts::MouseGuideIconPos_Select.x, StageSelectUIConsts::MouseGuideIconPos_Select.y);

	// 各ステージの描画を呼ぶ（キャンバスは共有する）
	for (const auto& list : m_spList)
	{
		list->Draw(m_canvas);
	}
}

// ============================================================
// 初期化
// ============================================================

void StageSelectUIObject::Setup()
{
	// 現在選択中のステージ番号を取得
	m_selectStageNo = SCENEMGR.GetStageNo();

	// ステージ数分のリストを召喚・設定
	const int minStageNo = STAGEMGR.GetMinStageNo();
	for (int stageNo = minStageNo; stageNo <= STAGEMGR.GetMaxStageNo(); stageNo++)
	{
		// 情報取得（無いステージ番号は飛ばす）
		const StageInfo* info = STAGEMGR.GetStageInfo(stageNo);
		if (!info) continue;

		// 0基準にして、配置する場所を決定
		const int indexNum = stageNo - minStageNo;
		const Math::Vector2 pos = Math::Vector2(
			StageSelectUIConsts::ListPosBase.x + StageSelectUIConsts::ListPosDiffX * (indexNum % StageSelectUIConsts::ListIndexX),
			StageSelectUIConsts::ListPosBase.y - StageSelectUIConsts::ListPosDiffY * (indexNum / StageSelectUIConsts::ListIndexX));

		// 箱準備・各値の設定
		const std::shared_ptr<StageListBox> box = std::make_shared<StageListBox>();
		box->SetStageNo(stageNo);
		box->SetDrawPos(pos);
		box->SetStageListName(info->m_stageListName);
		box->LoadStageThumbPath(info->m_stageThumbPath);

		// 追加
		m_spList.push_back(box);
	}

	// 画像ロード
	m_stageInfoFrameTex = SceneUIHelper::LoadTex(StageSelectUIConsts::StageInfoFramePath);
	ChangeThumbTex();

	m_mouseGuideTex_Move = SceneUIHelper::LoadGuideTex(MouseTexturesConsts::MouseAndKeyTexType::Mouse_Move);
	m_mouseGuideTex_Select = SceneUIHelper::LoadGuideTex(MouseTexturesConsts::MouseAndKeyTexType::Mouse_LeftClick);
}

void StageSelectUIObject::ChangeThumbTex()
{
	// ステージ情報が無ければ、今のサムネイルのままにする
	const StageInfo* info = STAGEMGR.GetStageInfo(m_selectStageNo);
	if (!info) return;

	m_stageThumbTex = KdAssets::Instance().m_textures.GetData(info->m_stageThumbPath);
}