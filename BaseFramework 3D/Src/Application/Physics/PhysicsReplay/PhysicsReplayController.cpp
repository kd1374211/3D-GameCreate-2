#include "PhysicsReplayController.h"
#include "../../Const/BowlingSystemConst.h"
#include "../../Scene/SceneManager.h"

void PhysicsReplayController::SetRecordingMode(bool isRecording)
{
	// 状態が変わったときだけバッファ・ステップをリセット
	if (m_isRecording == isRecording)
	{
		return;
	}

	m_isRecording = isRecording;
	Reset();
}

void PhysicsReplayController::RequestStartRecording()
{
	if (m_isRecording)
	{
		return;
	}

	m_isStartRequested = true;
}

void PhysicsReplayController::TryStartRecording()
{
	if (!m_isStartRequested || m_isRecording)
	{
		return;
	}

	m_isStartRequested = false;
	SetRecordingMode(true);
	SCENEMGR.SetPhysicsSpeed(PhysicsConsts::QuickPhysicSpeed);
}

void PhysicsReplayController::RequestFinishRecording()
{
	if (!m_isRecording)
	{
		return;
	}

	m_isFinishRequested = true;
}

void PhysicsReplayController::RequestTransitionFinish()
{
	if (!m_isRecording)
	{
		return;
	}

	m_isTransitionRequested = true;
}

void PhysicsReplayController::TryFinishRecording()
{
	if (!m_isRecording)
	{
		return;
	}

	// 移行予約済み、または先行記録が終了済みかつ再生が追いついていれば
	// 必ずこのタイミング（PostUpdate 末尾）で復元・終了させる
	if (m_isTransitionRequested || (m_isFinishRequested && IsPlayCaughtUp()))
	{
		// 次フレームから通常物理へ自然に移行できるよう、再生用の端数時間を引き継ぐ
		SCENEMGR.SetAccumulateTime(m_playAccumTime);
		RestoreAllAndReset();

		// 再生速度を通常にする
		SCENEMGR.SetPhysicsSpeed(PhysicsConsts::BasePhysicSpeed);
	}
}

void PhysicsReplayController::Reset()
{
	m_isStartRequested = false;
	m_isFinishRequested = false;
	m_isTransitionRequested = false;
	m_playStep = PhysicsReplayControllerConsts::PlayStartIndex;
	m_playStepThisFrame = 0;
	m_playAccumTime = 0.0f;
	m_buffer.Clear();
}

void PhysicsReplayController::CalcPlayStepThisFrame(float deltaGameTime)
{
	// 前のフレームでの再生ステップカウントを破棄
	m_playStepThisFrame = 0;

	// 記録モード中でなければ計算しない
	if (!m_isRecording)
	{
		return;
	}

	// 再生側の時間貯金を追加
	m_playAccumTime += deltaGameTime;

	// 貯金が貯まっている分だけ、1フレームの上限までステップ数を進める
	while (m_playAccumTime > PhysicsConsts::PhysicsStepRate && m_playStepThisFrame < PhysicsConsts::MaxStepPerFrame)
	{
		m_playStepThisFrame++;
		m_playAccumTime -= PhysicsConsts::PhysicsStepRate;
	}

	// 上限に達して、まだ貯金が溜まっている場合は、残りの時間を捨てる
	if (m_playAccumTime > PhysicsConsts::PhysicsStepRate)
	{
		m_playAccumTime = 0.0f;
	}
}

int PhysicsReplayController::GetRequiredPhysicsSteps(int plannedPhysicsSteps) const
{
	if (!m_isRecording)
	{
		return 0;
	}

	const int targetPlayStep = m_playStep + m_playStepThisFrame;
	const int availableRecordStep = m_buffer.GetRecordStep() + plannedPhysicsSteps;

	if (targetPlayStep > availableRecordStep)
	{
		return targetPlayStep - availableRecordStep;
	}

	return 0;
}

void PhysicsReplayController::DispatchPlayEventsAndAdvancePlaySteps()
{
	if (!m_isRecording)
	{
		return;
	}

	for (int i = 0; i < m_playStepThisFrame; i++)
	{
		// 最初にステップを更新する（最初の step 0 の再生時はまだ破棄しない）
		if (m_playStep >= 0)
		{
			m_buffer.AdvanceBaseStep();
		}
		m_playStep++;

		// イベントが実行済みでないなら実行する
		if (!m_buffer.IsEventsDispatched(m_playStep))
		{
			m_buffer.DispatchEvents(m_playStep);
		}
	}
}

void PhysicsReplayController::RegisterRestoreCallback(const JPH::BodyID& id, std::function<void(const BodySnapshot&)> onRestore)
{
	if (id.IsInvalid() || !onRestore)
	{
		return;
	}

	const uint32_t keyID = ConvertBodyIDToKey(id);
	m_restoreCallbacks[keyID] = std::move(onRestore);
}

void PhysicsReplayController::UnregisterRestoreCallback(const JPH::BodyID& id)
{
	if (id.IsInvalid())
	{
		return;
	}

	const uint32_t keyID = ConvertBodyIDToKey(id);
	m_restoreCallbacks.erase(keyID);
}

void PhysicsReplayController::RestoreAllAndReset()
{
	// DEBUG
	// 戻った先のステップ
	KdDebugGUI::Instance().AddLog(LogSheet::System, "Restore Gimmicks State to %d step\n", m_playStep);

	// 登録されたオブジェクトを現在の m_playStep の状態へ復元する
	for (const auto& [keyID, callback] : m_restoreCallbacks)
	{
		if (!callback)
		{
			continue;
		}

		if (const BodySnapshot* snapshot = m_buffer.GetSnapshotByKey(keyID, m_playStep))
		{
			callback(*snapshot);
		}
	}

	// 復元完了後に記録モードをオフにしてバッファをリセット
	m_isRecording = false;
	Reset();
}