#include "ThrowFlowHandler.h"
#include "../CharaHandler/CharaHandler.h"
#include "../PinHandler/PinHandler.h"

#include "../../Const/ThrowDebugLog.h"

#ifdef THROW_DEBUG_LOG
#include "../../GameObject/BowlingPin/PinBase/PinBase.h"
#include "../../Physics/PhysicsManager.h"
#include "../../Physics/PhysicsWorld.h" 

namespace
{
	// 物理ボディ1つぶんの状態をログに出す（本番・SimのBodyInterfaceを共通化）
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

void ThrowFlowHandler::Init(bool isSimulation, PhysicsWorld* simWorld)
{
	Reset();

	// シミュレーション用かどうかとシミュレーションワールドを保持
	m_isSimulation = isSimulation;
	m_pSimWorld = simWorld; 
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

	// シミュレーション時は入力有効化を行わない
	if (m_isSimulation) return;

	if (const auto chara = m_wpCharaHandler.lock())
	{
		chara->StartThrow();
	}
}

void ThrowFlowHandler::OnThrowExecuted() 
{ 
#ifdef THROW_DEBUG_LOG 
	// 本番・Sim共通：実際に投球が実行されたタイミングでログを開始し、READYスナップショットを出力 
	if (m_isSimulation) 
	{ 
		THROW_LOG_BEGIN_SIM(); 
	} 
	else 
	{ 
		THROW_LOG_BEGIN(); 
	} 

	const auto logChara = m_wpCharaHandler.lock(); 
	const auto logPin = m_wpPinHandler.lock(); 
	if (logChara && logPin) 
	{ 
		JPH::BodyInterface& bodyInterface = (m_isSimulation && m_pSimWorld) 
			? m_pSimWorld->GetBodyInterface() 
			: PHYSICSMGR.GetBodyInterface(); 
		LogSnapshot(bodyInterface, "READY", *logChara, *logPin); 
	} 
#endif
}

void ThrowFlowHandler::FixedUpdate()
{
	if ((m_state == State::Idle || m_state == State::Finished) && !m_isSimulation) return;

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

	const bool isFinished = m_evaluator.Step(stepState);

#ifdef THROW_DEBUG_LOG
	const int currentStep = m_evaluator.GetTotalThrowSteps();
	THROW_LOG_STEP(currentStep);

	if (ThrowDebugLog::IsActive())
	{
		JPH::BodyInterface& bodyInterface = (m_isSimulation && m_pSimWorld)
			? m_pSimWorld->GetBodyInterface()
			: PHYSICSMGR.GetBodyInterface();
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

		THROW_LOG_ALWAYS("FINISHED strike=%d steps=%d", m_evaluator.IsStrikeFinish(), m_evaluator.GetTotalThrowSteps());
		THROW_LOG_END();
	}
}


void ThrowFlowHandler::FinishForcibly()
{
	m_evaluator.ForceFinish();
	m_state = State::Finished;

	THROW_LOG_ALWAYS("FORCE_FINISH steps=%d", m_evaluator.GetTotalThrowSteps());
	THROW_LOG_END();
}