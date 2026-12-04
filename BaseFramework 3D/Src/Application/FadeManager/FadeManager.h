#pragma once

// フェードの状態
enum class FadeState
{
	None,
	FadeIn,
	FadeOut
};

// FadeManager 用の定数（仮定義）
struct FadeManagerConsts
{
	// 1秒あたりのアルファ変化量
	static constexpr float AlphaChange = 2.5f;
};

// フェードイン・アウトを管理するシングルトン
class FadeManager
{
public:

	static FadeManager& Instance()
	{
		static FadeManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	FadeManager(const FadeManager&) = delete;
	FadeManager& operator=(const FadeManager&) = delete;
	FadeManager(FadeManager&&) = delete;
	FadeManager& operator=(FadeManager&&) = delete;

	// --- 初期化・更新・描画 ---
	void Init();
	void Update();
	void DrawFade();	// 最後に呼ぶ

	// --- フェードイン・アウトの開始 ---
	// flg は、フェードの終了時に true になる（開始時に false に戻る）。ポインタ先は、フェードが終わるまで有効にしておくこと
	void StartFadeIn(bool* flg);
	void StartFadeOut(bool* flg);

	// --- 外部からの確認用 ---
	bool IsFadeInEnd() const { return (m_fadeJustEnded && m_alpha <= 0.0f); }
	bool IsFadeOutEnd() const { return (m_fadeJustEnded && m_alpha >= 1.0f); }
	bool GetIsFade() const { return m_isFade; }

private:

	FadeManager() = default;
	~FadeManager() = default;

	// フェードの開始（共通処理）
	void StartFade(FadeState state, bool* flg);

	// フェードの終了（共通処理）
	void EndFade(float finalAlpha);

	// ステート
	FadeState m_fadeState = FadeState::None;

	// フェード中か
	bool m_isFade = false;

	// 透明度
	float m_alpha = 0.0f;

	// このフレームで終了したか
	bool m_fadeJustEnded = false;

	// 終了時に遠隔でオンにするフラグ（開始時に設定、終了時に使って解除）
	bool* m_remoteActiveFlg = nullptr;
};

#define FADEMGR FadeManager::Instance()