#pragma once
#include "../BaseScene/BaseScene.h"

class TPSCamera;
class GameUIObjects;
class PinHandler;
class ScoreHandler;
class CharaHandler;
class ThrowFlowHandler;

// シーン状況
enum class SceneState
{
	Waiting,
	Playing,
	CheckAndClean,
	MiddleResult,
	End
};

class GameScene : public BaseScene
{
public:

	GameScene() = default;
	~GameScene() override = default;

	void Init() override;

private:

	// Game内の仮定義
	struct GameSceneConsts
	{
		// カウントダウン
		static constexpr float CountDownOnRollEnd_Strike = 1.0f;	// 投球終了後のカウントダウン(ストライク時)
		static constexpr float CountDownOnRollEnd = 0.2f;			// 投球終了後のカウントダウン
		static constexpr float CountDownOnFinish = 2.0f;			// F10終了後のカウントダウン

		// 流れるテキスト
		static constexpr int MovingTextCount = 4;
		static constexpr int MovingTextColorGreen = 3;
		static constexpr float MovingTextsSpawn[MovingTextCount] = { 3.2f, 2.2f, 1.2f, 0.2f };
	};

	void Event() override;
	void PostJoltEvent() override;

	// --- 初期化 ---
	void CreateHandlers();								// 各ハンドラーの生成と設定
	std::shared_ptr<TPSCamera> CreateCameras();			// カメラの生成と登録（通常カメラを返す）
	void LinkCameraToPlayer(const std::shared_ptr<TPSCamera>& camera);	// 通常カメラとプレイヤーを関連付ける
	void CreateUI();									// UIの生成とプレイヤーへの設定

	// --- レーン・状態の管理 ---
	void SetUpLane();									// レーンの準備
	void Reset();										// フラグのリセット
	void StartNextLane();								// フェードインして新しいレーンを生成し、待機ステートに移る
	void StartNextThrow(const std::shared_ptr<GameUIObjects>& spUI);	// 次の投球を始める（投球開始テキストなど）
	void EnterCheckAndClean();							// 投球後の確認ステートに入る（フラグと投球フローを初期化する）

	// --- 各ステートの更新 ---
	void UpdateWaiting();
	void UpdatePlaying();
	void UpdateCheckAndClean();
	void UpdateMiddleResult();
	void UpdateEnd();

	// --- 投球終了 ---
	void BeginRollEndCountdown();	// 投球終了が確定したので、余韻カウントダウンに移る
	void EndRolling();				// 投球終了処理

	// --- デバッグ ---
	bool UpdateDebugInput();		// デバッグ入力の処理（ステートが変わったら true）
	void LogMainThrowResults();		// 実際の投球結果をログ出力

	// --- メンバ変数 ---

	// カウントダウン
	float m_countdownTimer = 0.0f;

	// 投球終了確認フラグ
	bool m_isRollEndWaiting = false;

	// ゲームUI
	std::weak_ptr<GameUIObjects> m_wpUI;

	// 現在のシーン状況
	SceneState m_currentSceneState = SceneState::Waiting;

	// 投球開始テキスト消滅確認
	bool m_isThrowStartTextEnd = false;

	// フェードイン終了確認
	bool m_isFadeInEnd = false;

	// 次レーンの準備
	bool m_isFrameChangeReady = false;

	// シーン変更準備
	bool m_isSceneChangeReady = false;

	// ピン制御用
	std::shared_ptr<PinHandler> m_cPinHandler = nullptr;

	// スコア管理・投球管理・フレーム管理
	std::shared_ptr<ScoreHandler> m_cScoreHandler = nullptr;

	// プレイヤー制御用
	std::shared_ptr<CharaHandler> m_cCharaHandler = nullptr;

	// 投球フロー管理用
	std::shared_ptr<ThrowFlowHandler> m_cThrowFlowHandler = nullptr;
};