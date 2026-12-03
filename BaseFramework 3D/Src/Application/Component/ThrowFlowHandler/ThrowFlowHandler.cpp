#include "ThrowFlowHandler.h"
#include "../CharaHandler/CharaHandler.h"
#include "../PinHandler/PinHandler.h"

// ============================================================
// 初期化・リセット
// ============================================================

void ThrowFlowHandler::Init()
{
	Reset();
}

void ThrowFlowHandler::Reset()
{
	m_state = State::Idle;
	m_evaluator.Reset();
}

// ============================================================
// 投球フローの制御
// ============================================================

void ThrowFlowHandler::BeginThrow()
{
	m_evaluator.Reset();
	m_state = State::Ready;

	if (const auto chara = m_wpCharaHandler.lock())
	{
		chara->StartThrow();
	}
}

void ThrowFlowHandler::FixedUpdate()
{
	if (m_state == State::Idle || m_state == State::Finished) return;

	const auto chara = m_wpCharaHandler.lock();
	const auto pin = m_wpPinHandler.lock();
	if (!chara || !pin)
	{
		// ハンドラーが取得できない場合は、詰み防止のため強制終了
		FinishForcibly();
		return;
	}

	// 1. 投球待ち状態：ボールが投げられたかを確認（投げられたら、同じステップから判定を始める）
	if (m_state == State::Ready)
	{
		chara->CheckBallThrow();
		if (!chara->IsBallThrown()) return;

		m_state = State::Rolling;
	}

	// 2. 投球中状態
	UpdateRolling(*chara, *pin);
}

void ThrowFlowHandler::ForceFinish()
{
	// 投球中のみ有効
	if (m_state != State::Rolling) return;

	FinishForcibly();
}

// ============================================================
// 内部処理
// ============================================================

void ThrowFlowHandler::UpdateRolling(CharaHandler& chara, PinHandler& pin)
{
	// 現在の物理状態を収集してコア判定器へ渡す
	ThrowStepState stepState;
	stepState.isAllPinsFallen = pin.CheckIsAllPinsFallen();
	stepState.isBallRolling = chara.IsBallRolling();
	stepState.isAnyPinMoving = pin.CheckIsAnyPinMoving();

	if (m_evaluator.Step(stepState))
	{
		m_state = State::Finished;
	}
}

void ThrowFlowHandler::FinishForcibly()
{
	m_evaluator.ForceFinish();
	m_state = State::Finished;
}