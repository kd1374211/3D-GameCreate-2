#pragma once
#include "../SceneUIHelper.h"

class StageListBox;

class StageSelectUIObject : public KdGameObject
{
public:

	StageSelectUIObject() { Setup(); }
	~StageSelectUIObject() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void DrawSprite() override;

	// --- 確認 ---
	int GetSelectedStageNo() const { return m_selectStageNo; }	// 選択チェック
	bool GetIsSelect() const { return m_isCursorOnAnyStage; }	// カーソルがあるか

private:

	// StageSelect内の仮定義
	struct StageSelectUIConsts
	{
		// リスト配置
		static constexpr int ListIndexX = 2;
		static constexpr Math::Vector2 ListPosBase = Math::Vector2(-475.0f, 255.0f);
		static constexpr float ListPosDiffX = 290.0f;
		static constexpr float ListPosDiffY = 170.0f;

		// 詳細ウィンドウ領域
		static constexpr Math::Vector2 DetailWindowPos = Math::Vector2(310.0f, 20.0f);
		static constexpr Math::Vector2 DetailWindowSize = Math::Vector2(620.0f, 640.0f);
		static constexpr Math::Vector2 ThumbnailPos = Math::Vector2(320.0f, 165.0f);
		static constexpr Math::Vector2 ThumbnailSize = Math::Vector2(480.0f, 270.0f);

		// テキスト
		static constexpr Math::Vector2 StageNamePos = Math::Vector2(310.0f, -30.0f);
		static constexpr Math::Vector2 BestScoreTextPos = Math::Vector2(310.0f, -160.0f);

		// 操作ガイド（アイコンの位置に合わせて、空白で間を空けている）
		static constexpr const char* MouseGuideText = "      : 選択       : 決定";
		static constexpr Math::Vector2 MouseGuideTextPos = Math::Vector2(0.0f, -330.0f);
		static constexpr Math::Vector2 MouseGuideIconPos_Move = Math::Vector2(-165.0f, -330.0f);
		static constexpr Math::Vector2 MouseGuideIconPos_Select = Math::Vector2(90.0f, -330.0f);

		// 画像
		static constexpr const char* StageInfoFramePath = "Asset/Textures/UI/SceneUI/StageSelect/StageInfoFrame.png";
	};

	void Setup();
	void ChangeThumbTex();	// サムネイル画像変更

	// --- メンバ変数 ---

	// ステージウィンドウフレーム
	std::shared_ptr<KdTexture> m_stageInfoFrameTex = nullptr;

	// ステージサムネイル
	std::shared_ptr<KdTexture> m_stageThumbTex = nullptr;

	// 現在の選択ステージ番号
	int m_selectStageNo = 0;

	// ステージリスト分のフレーム用意
	std::vector<std::shared_ptr<StageListBox>> m_spList;

	// このフレームでいずれかのステージにカーソルがあるか
	bool m_isCursorOnAnyStage = false;

	// ステージリストの描画で共有するキャンバス
	SceneUIHelper::WindowCanvas m_canvas;

	// ガイド用画像
	std::shared_ptr<KdTexture> m_mouseGuideTex_Move = nullptr;
	std::shared_ptr<KdTexture> m_mouseGuideTex_Select = nullptr;
};