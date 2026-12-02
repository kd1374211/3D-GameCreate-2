#include "ThrowEndEvaluator.h"

void ThrowEndEvaluator::Reset()
{
	m_stopCheckSteps = 0;
	m_totalThrowSteps = 0;
	m_isFinished = false;
	m_isStrikeFinish = false;
}

bool ThrowEndEvaluator::Step(const ThrowStepState& state)
{
	if (m_isFinished) return true;

	// 投球開始からの総ステップ数を加算
	++m_totalThrowSteps;

	// 1. 全ピン倒壊チェック（ストライク・スペア確定）
	if (state.isAllPinsFallen)
	{
		m_isFinished = true;
		m_isStrikeFinish = true;
		return true;
	}

	// 2. ボールと全ピンの静止継続チェック
	if (state.isBallRolling || state.isAnyPinMoving)
	{
		m_stopCheckSteps = 0;
	}
	else
	{
		++m_stopCheckSteps;
		if (m_stopCheckSteps >= ThrowEndConsts::StopConfirmSteps)
		{
			m_isFinished = true;
			m_isStrikeFinish = false;
			return true;
		}
	}

	// 3. 安全装置（最大ステップ数到達で強制終了）
	if (m_totalThrowSteps >= ThrowEndConsts::MaxThrowSteps)
	{
		m_isFinished = true;
		m_isStrikeFinish = false;
		return true;
	}

	return false;
}

void ThrowEndEvaluator::ForceFinish()
{
	if (!m_isFinished)
	{
		m_isFinished = true;
		m_isStrikeFinish = false;
	}
}
