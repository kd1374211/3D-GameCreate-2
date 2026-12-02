#include "ThrowFlowHandler.h"
#include "../ThrowEndEvaluator/ThrowEndEvaluator.h"
#include "../CharaHandler/CharaHandler.h"
#include "../PinHandler/PinHandler.h"

void ThrowFlowHandler::Init()
{
	// ThrowEndEvaluatorの生成
	m_spEvaluator = std::make_shared<ThrowEndEvaluator>();

	Reset();
}

void ThrowFlowHandler::Reset()
{
	m_state = State::Idle;
	m_spEvaluator->Reset();
}

void ThrowFlowHandler::BeginThrow()
{
	m_spEvaluator->Reset();
	m_state = State::Ready;

	if (const auto& chara = m_wpCharaHandler.lock())
	{
		chara->StartThrow();
	}
}

void ThrowFlowHandler::FixedUpdate()
{
	if (m_state == State::Idle || m_state == State::Finished) return;

	const auto& chara = m_wpCharaHandler.lock();
	const auto& pin = m_wpPinHandler.lock();
	if (!chara || !pin)
	{
		// ハンドラーが取得できない場合は詰み防止のため強制終了
		ForceFinish();
		return;
	}

	// 1. 投球待ち状態：ボールが投げられたかを確認
	if (m_state == State::Ready)
	{
		chara->CheckBallThrow();
		if (chara->IsBallThrown())
		{
			m_state = State::Rolling;
		}
		else
		{
			return;
		}
	}

	// 2. 投球中状態：現在の物理状態を収集してコア判定器へ渡す
	if (m_state == State::Rolling)
	{
		ThrowStepState stepState;
		stepState.isAllPinsFallen = pin->CheckIsAllPinsFallen();
		stepState.isBallRolling = chara->IsBallRolling();
		stepState.isAnyPinMoving = pin->CheckIsAnyPinMoving();

		if (m_spEvaluator->Step(stepState))
		{
			m_state = State::Finished;
		}
	}
}

void ThrowFlowHandler::ForceFinish()
{
	if (m_state == State::Rolling)
	{
		m_spEvaluator->ForceFinish();
		m_state = State::Finished;
	}
}

bool ThrowFlowHandler::IsStrikeFinish() const
{
	return m_spEvaluator->IsStrikeFinish();
}

int ThrowFlowHandler::GetTotalThrowSteps() const
{
	return m_spEvaluator->GetTotalThrowSteps();
}
