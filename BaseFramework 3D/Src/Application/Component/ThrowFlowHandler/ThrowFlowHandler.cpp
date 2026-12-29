#include "ThrowFlowHandler.h"
#include "../CharaHandler/CharaHandler.h"
#include "../PinHandler/PinHandler.h"

#include "../../Physics/PhysicsReplay/PhysicsReplayController.h"
#include "../../Scene/SceneManager.h"

#include "../../Const/BowlingSystemConst.h"
#include "../../Const/ThrowDebugLog.h"

#include "../../GameObject/BowlingPin/PinBase/PinBase.h"
#include "../../GameObject/BowlingBall/BowlingBall.h"
#include "../../Physics/PhysicsManager.h"

#ifdef THROW_DEBUG_LOG

namespace
{
	// 物理ボディ1つぶんの状態をログに出す
	void LogBody(JPH::BodyInterface& bodyInterface, const char* tag, int index, const JPH::BodyID& id)
	{
		if (id.IsInvalid()) return;

		const auto pos = bodyInterface.GetPosition(id);
		const auto rot = bodyInterface.GetRotation(id);
		const auto lin = bodyInterface.GetLinearVelocity(id);
		const auto ang = bodyInterface.GetAngularVelocity(id);

		THROW_LOG("  %s%d id=%u active=%d pos=%.9g,%.9g,%.9g rot=%.9g,%.9g,%.9g,%.9g lin=%.9g,%.9g,%.9g ang=%.9g,%.9g,%.9g",
			tag, index, id.GetIndexAndSequenceNumber(), bodyInterface.IsActive(id) ? 1 : 0,
			pos.GetX(), pos.GetY(), pos.GetZ(),
			rot.GetX(), rot.GetY(), rot.GetZ(), rot.GetW(),
			lin.GetX(), lin.GetY(), lin.GetZ(),
			ang.GetX(), ang.GetY(), ang.GetZ());
	}

	// ボールと、アクティブな全ピンの状態をログに出す
	void LogSnapshot(JPH::BodyInterface& bodyInterface, const char* label, CharaHandler& chara, PinHandler& pin)
	{
		THROW_LOG("%s", label);

		LogBody(bodyInterface, "ball", 0, chara.GetBodyID());

		for (const auto& spPin : pin.GetActivePins())
		{
			if (spPin)
			{
				LogBody(bodyInterface, "pin", spPin->GetPinIndex(), spPin->GetBodyID());
			}
		}
	}
}
#endif

// ============================================================
// 初期化・リセット
// ============================================================

void ThrowFlowHandler::Init()
{
	Reset();
}

void ThrowFlowHandler::Reset()
{
	THROW_LOG_END();	// 出力中のログがあれば閉じる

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

void ThrowFlowHandler::OnThrowExecuted()
{
	// 投球実行時に先行記録モードをオンにし、物理を加速させる
	REPLAYCONTROL.SetRecordingMode(true);
	SCENEMGR.SetPhysicsSpeed(PhysicsConsts::QuickPhysicSpeed);

#ifdef THROW_DEBUG_LOG 
	THROW_LOG_BEGIN();

	const auto logChara = m_wpCharaHandler.lock();
	const auto logPin = m_wpPinHandler.lock();
	if (logChara && logPin)
	{
		JPH::BodyInterface& bodyInterface = PHYSICSMGR.GetBodyInterface();
		LogSnapshot(bodyInterface, "READY", *logChara, *logPin);
	}
#endif
}

void ThrowFlowHandler::FixedUpdate()
{
	if (m_state == State::Idle || m_state == State::Finished || m_state == State::ForceFinished) return;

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
	// 投球中、または通常終了後の再生待ち中のみ有効
	if (m_state != State::Rolling && m_state != State::Finished) return;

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

	const bool isFinished = m_evaluator.Step(stepState);

#ifdef THROW_DEBUG_LOG
	const int currentStep = m_evaluator.GetTotalThrowSteps();
	THROW_LOG_STEP(currentStep);

	if (ThrowDebugLog::IsActive())
	{
		JPH::BodyInterface& bodyInterface = PHYSICSMGR.GetBodyInterface();
		char label[64];
		snprintf(label, sizeof(label), "STEP %d", currentStep);
		LogSnapshot(bodyInterface, label, chara, pin);
		THROW_LOG("  flags allFallen=%d ballRolling=%d pinMoving=%d finished=%d",
			stepState.isAllPinsFallen, stepState.isBallRolling, stepState.isAnyPinMoving, isFinished);
	}
#endif

	if (isFinished)
	{
		m_state = State::Finished;

		// 先行物理の終了を予約し、物理進行を停止する
		REPLAYCONTROL.RequestFinishRecording();
		SCENEMGR.SetPhysicsSpeed(PhysicsConsts::PhysicsStop);

		THROW_LOG_ALWAYS("FINISHED strike=%d steps=%d", m_evaluator.IsStrikeFinish(), m_evaluator.GetTotalThrowSteps());
		THROW_LOG_END();

		// DEBUG
		// 先行の結果をログ出力
		KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Physics Record Results\n");
		KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "Total Steps : %d\n", GetTotalThrowSteps());
		KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "All Pins Fallen : %d\n", IsStrikeFinish());

		if (auto spCharaHandler = m_wpCharaHandler.lock())
		{
			if (const auto spBall = spCharaHandler->GetPlayerBall())
			{
				KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PlayerPos : %.2f, %.2f, %.2f\n", spBall->GetPos().x, spBall->GetPos().y, spBall->GetPos().z);
			}
		}

		if (auto spPinHandler = m_wpPinHandler.lock())
		{
			KdDebugGUI::Instance().AddLog(LogSheet::Simulation, "PinFallen : %d\n", spPinHandler->GetFallenPinCount());
		}
	}
}


void ThrowFlowHandler::FinishForcibly()
{
	m_evaluator.ForceFinish();
	m_state = State::ForceFinished;

	// 先行物理の終了を予約し、物理進行を停止する
	REPLAYCONTROL.RequestFinishRecording();
	SCENEMGR.SetPhysicsSpeed(PhysicsConsts::PhysicsStop);

	THROW_LOG_ALWAYS("FORCE_FINISH steps=%d", m_evaluator.GetTotalThrowSteps());
	THROW_LOG_END();
}