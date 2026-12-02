#pragma once

class CharaHandler;
class PinHandler;
class ThrowEndEvaluator;

class ThrowFlowHandler
{
public:
	enum class State
	{
		Idle,     // 待機中（テキスト演出中や投球終了後など）
		Ready,    // 投球準備完了（プレイヤーの投球操作待ち）
		Rolling,  // 投球中（物理ステップごとに終了条件を監視中）
		Finished  // 1投球終了確定
	};

	void Init();
	void Reset();

	// 投球開始（プレイヤー入力を有効化して Ready に遷移）
	void BeginThrow();

	// 毎物理ステップの確定後（GameScene::PostJoltEvent）で呼び出す
	void FixedUpdate();

	// プレイヤー操作（右クリックなど）による強制終了
	void ForceFinish();

	// 依存ハンドラーの登録
	void RegistCharaHandler(const std::shared_ptr<CharaHandler>& handler) { m_wpCharaHandler = handler; }
	void RegistPinHandler(const std::shared_ptr<PinHandler>& handler) { m_wpPinHandler = handler; }

	// 状態取得
	State GetState() const { return m_state; }
	bool IsFinished() const { return m_state == State::Finished; }
	bool IsStrikeFinish() const;
	int GetTotalThrowSteps() const;

private:
	State m_state = State::Idle;

	std::shared_ptr<ThrowEndEvaluator> m_spEvaluator;

	std::weak_ptr<CharaHandler> m_wpCharaHandler;
	std::weak_ptr<PinHandler>   m_wpPinHandler;
};