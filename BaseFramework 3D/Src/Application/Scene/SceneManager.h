#pragma once
#include "../Const/BowlingSystemConst.h"

class BaseScene;

class SceneManager
{
public:

	// シーン情報
	enum class SceneType
	{
		Title,
		StageSelect,
		Game,
		Result
	};

	// シングルトンパターン
	// 常に存在する && 必ず1つしか存在しない(1つしか存在出来ない)
	// どこからでもアクセスが可能で便利だが
	// 何でもかんでもシングルトンという思考はNG
	static SceneManager& Instance()
	{
		static SceneManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	SceneManager(const SceneManager&) = delete;
	SceneManager& operator=(const SceneManager&) = delete;
	SceneManager(SceneManager&&) = delete;
	SceneManager& operator=(SceneManager&&) = delete;

	// --- 初期化・終了 ---
	// マネージャーの初期化（開始シーンに切り替え）
	// インスタンス生成(アプリ起動)時にコンストラクタで自動実行はしないでおく
	void Init();
	void Release();

	// --- 更新 ---
	void PreUpdate();
	void Update();
	void JoltUpdate();
	void PostUpdate();

	// --- 描画 ---
	void PreDraw();
	void Draw();
	void DrawSprite();
	void DrawDebug();

	// --- シーン ---
	// 次のシーンをセット (次のフレームから切り替わる)
	void SetNextScene(SceneType nextScene) { m_nextSceneType = nextScene; }

	// 現在のシーン取得
	SceneType GetCurrentSceneType() const { return m_currentSceneType; }

	// --- オブジェクト ---
	const std::list<std::shared_ptr<KdGameObject>>& GetObjList();			// 現在のシーンのオブジェクトリストを取得
	void AddObject(const std::shared_ptr<KdGameObject>& obj);				// 現在のシーンにオブジェクトを追加

	// --- ゲームスピード ---
	void SetGameSpeed(float speed) { m_gameSpeedMulti = speed; }
	float GetGameSpeed() const { return m_gameSpeedMulti; }
	float GetDeltaGameTime() const;

	// --- 物理ステップ（固定の DT に合わせた時間貯金） ---
	void ResetAccumulator()
	{
		m_stepThisFrame = 0;
		m_accumulator = 0.0f;
	}
	int GetStepThisFrame() const { return m_stepThisFrame; }
	bool IsStepThisFrame()const { return m_stepThisFrame >= 1; }
	float GetAccumulateTime() const { return m_accumulator; }

	// --- ステージ番号 ---
	void SetStageNo(int no) { m_stageNo = no; }
	int GetStageNo() const { return m_stageNo; }

	// --- リザルト保管 ---
	const ScoreDatas::GameResult& GetGameResult() const { return m_lastGameResult; }
	void SetGameResult(const ScoreDatas::GameResult& result) { m_lastGameResult = result; }

private:

	SceneManager() = default;
	~SceneManager() = default;

	// シーン切り替え関数
	void ChangeScene(SceneType sceneType);

	// このフレームで進める物理ステップ数を計算する
	void CalcStepThisFrame();

	// --- メンバ変数 ---

	// 現在のシーンのインスタンスを保持しているポインタ
	std::shared_ptr<BaseScene> m_currentScene = nullptr;

	// 現在のシーンの種類を保持している変数
	SceneType m_currentSceneType = SceneType::Title;

	// 次のシーンの種類を保持している変数
	SceneType m_nextSceneType = m_currentSceneType;

	// ステージ番号
	int m_stageNo = 1;

	// ゲーム速度
	float m_gameSpeedMulti = 1.0f;

	// 時間貯金
	float m_accumulator = 0.0f;

	// このフレームで進めるステップ数
	int m_stepThisFrame = 0;

	// リザルト一時保管
	ScoreDatas::GameResult m_lastGameResult;
};

#define SCENEMGR SceneManager::Instance()