#pragma once
#include "../../SceneUIHelper.h"

class StageListBox : public KdGameObject
{
public:

	StageListBox() { Setup(); }
	~StageListBox() override = default;

	// --- 基本サイクル ---
	void Update() override;
	void Draw(SceneUIHelper::WindowCanvas& canvas);	// 描画（キャンバスは、呼び出し側のものを共有する）

	// --- 設定 ---
	void SetDrawPos(const Math::Vector2& pos) { m_drawPos = pos; }				// 描画位置設定
	void SetStageNo(int no) { m_stageNo = no; }									// ステージ番号設定
	void SetStageListName(const std::string& name) { m_stageName = name; }		// ステージ名設定
	void LoadStageThumbPath(const std::string& path);							// サムネイルのロード

	// --- 確認 ---
	bool GetIsCursor() const { return m_isCursorThisFrame; }	// このフレームでカーソルがあるかの確認
	int GetStageNo() const { return m_stageNo; }				// 番号確認

private:

	// このクラスの定数
	struct StageListBoxConsts
	{
		// サムネイル画像サイズ
		static constexpr Math::Vector2 ListBoxTexSize = Math::Vector2(250.0f, 145.0f);
		static constexpr Math::Vector2 ThumbTexSize = Math::Vector2(240.0f, 135.0f);

		// ステージ名表記用のボックスの描画情報
		static constexpr Math::Vector2 StageNamePosOfs = Math::Vector2(0, -52.5f);
		static constexpr Math::Vector2 StageNameBoxSize = Math::Vector2(125.0f, 20.0f);
		static constexpr Math::Color StageNameBoxColor = Math::Color(0.0f, 0.0f, 0.0f, 0.8f);

		// 判定サイズ
		static constexpr Math::Vector2 BoxHitSizeHalf = Math::Vector2(125.0f, 72.5f);

		// 拡大倍率
		static constexpr float OnCursorSizeMultiMin = 1.0f;
		static constexpr float OnCursorSizeMultiMax = 1.05f;

		// 拡大・縮小速度
		static constexpr float SizeChangeSpeed = 0.5f;

		// 画像
		static constexpr const char* ListFramePath = "Asset/Textures/UI/SceneUI/StageSelect/StageFrame.png";
	};

	void Setup();

	// --- メンバ変数 ---

	// ステージリストフレーム
	std::shared_ptr<KdTexture> m_stageListFrameTex = nullptr;

	// ステージサムネイル画像
	std::shared_ptr<KdTexture> m_stageThumbTex = nullptr;

	// 前のフレームでカーソルがあったか
	bool m_wasCursorLastFrame = false;
	// このフレームでカーソルがあるか
	bool m_isCursorThisFrame = false;

	// 拡大倍率
	float m_sizeMulti = StageListBoxConsts::OnCursorSizeMultiMin;

	// 描画位置
	Math::Vector2 m_drawPos = Math::Vector2::Zero;

	// ステージ名
	std::string m_stageName = "";

	// ステージ番号
	int m_stageNo = 0;
};