#pragma once
#include "../ThrowEndEvaluator/ThrowEndEvaluator.h"

class CharaHandler;
class PinHandler;
class PhysicsWorld;

class ThrowFlowHandler
{
public:

	enum class State
	{
		Idle,		// 待機中（テキスト演出中や投球終了後など）
		Ready,		// 投球準備完了（プレイヤーの投球操作待ち）
		Rolling,	// 投球中（物理ステップごとに終了条件を監視中）
		Finished	// 1投球終了確定
	};

	// --- 初期化・リセット ---
	void Init(bool isSimulation = false, PhysicsWorld* simWorld = nullptr);
	void Reset();

	// --- 投球フローの制御 ---
	void BeginThrow();		// 投球開始（プレイヤー入力を有効化して Ready に遷移）
	void OnThrowExecuted();	// 実際にボールが投げられた瞬間の処理（ログ開始・READYスナップショット記録
	void FixedUpdate();		// 毎物理ステップの確定後（GameScene::PostJoltEvent）で呼び出す
	void ForceFinish();		// プレイヤー操作（右クリックなど）による強制終了（Rolling 中のみ有効）

	// --- 依存ハンドラーの登録 ---
	void RegistCharaHandler(const std::shared_ptr<CharaHandler>& handler) { m_wpCharaHandler = handler; }
	void RegistPinHandler(const std::shared_ptr<PinHandler>& handler) { m_wpPinHandler = handler; }

	// --- 状態取得 ---
	State GetState() const { return m_state; }
	bool IsFinished() const { return m_state == State::Finished; }
	bool IsStrikeFinish() const { return m_evaluator.IsStrikeFinish(); }
	int GetTotalThrowSteps() const { return m_evaluator.GetTotalThrowSteps(); }

private:

	// 投球中：現在の物理状態を収集して、判定器へ渡す
	void UpdateRolling(CharaHandler& chara, PinHandler& pin);

	// 状態に関わらず強制的に終了する（ハンドラーが失われたときの詰み防止用）
	void FinishForcibly();

	State m_state = State::Idle;

	ThrowEndEvaluator m_evaluator;

	std::weak_ptr<CharaHandler> m_wpCharaHandler;
	std::weak_ptr<PinHandler> m_wpPinHandler;

	// シミュレーション用
	bool m_isSimulation = false;
	PhysicsWorld* m_pSimWorld = nullptr;
};