#include "PhysicsReplayBuffer.h"

void PhysicsReplayBuffer::Clear()
{
	// 記録のクリア
	m_stepRecords.clear();

	// 記録番号のリセット
	m_recordStep = PhysicsReplayBufferConsts::StartIndex;
	m_baseStep = PhysicsReplayBufferConsts::StartIndex;
}

void PhysicsReplayBuffer::AdvanceRecordStep()
{
	// 番号を増加
	m_recordStep++;

	// 初回記録時に先頭インデックスを 0 に揃える
	if (m_baseStep < 0)
	{
		m_baseStep = 0;
	}

	// 新規作成
	m_stepRecords.emplace_back();
}

void PhysicsReplayBuffer::AdvanceBaseStep()
{
	// ステップの追い越しチェック
	if (m_stepRecords.empty() || m_baseStep >= m_recordStep) return;

	// baseStepが0以上ならデータをpop
	if (m_baseStep >= 0) m_stepRecords.pop_front();

	// データの開始位置を進める
	m_baseStep++;
}

void PhysicsReplayBuffer::RecordSnapshot(const JPH::BodyID& id, const BodySnapshot& snapshot)
{
	// IDが無効の場合リターン
	if (id.IsInvalid()) return;

	// 現在のStepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(m_recordStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return;

	// インデックスのスナップショットを取得
	auto& snapShots = m_stepRecords[recordIndex].m_snapshots;

	// IDを登録用のIDに変換
	const uint32_t keyID = ConvertBodyIDToKey(id);

	// その番号内のデータにまだないことを確認
	if (snapShots.find(keyID) != snapShots.end())
	{
		// DEBUG
		// 既にあれば上書き＆システム用に通知
		KdDebugGUI::Instance().AddLog(LogSheet::System, "StepRecordsが上書きされました\n");
	}

	// 登録 or 上書き
	snapShots[keyID] = snapshot;
}

void PhysicsReplayBuffer::PushEvent(std::function<void()> event)
{
	// 現在のStepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(m_recordStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return;

	// イベントを取得
	auto& events = m_stepRecords[recordIndex].m_events;

	// イベントに追加
	events.push_back(std::move(event));
}

void PhysicsReplayBuffer::RecordIsPinFallen(int index, bool isFallen)
{
	// インデックスが無効の場合リターン
	if (index < 0 || index >= BowlingSystemConsts::PinCount) return;

	// 現在のStepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(m_recordStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return;

	// ピンの倒れ情報を取得
	auto& pinFallen = m_stepRecords[recordIndex].m_isPinFallen;

	// index番目の情報を更新
	pinFallen[index] = isFallen;
}

const BodySnapshot* PhysicsReplayBuffer::GetSnapshotByBodyID(const JPH::BodyID& id, int playStep) const
{
	// IDが無効の場合リターン
	if (id.IsInvalid()) return nullptr;

	// IDを登録用のIDに変換
	const uint32_t keyID = ConvertBodyIDToKey(id);

	// キーを使い検索
	return GetSnapshotByKey(keyID, playStep);
}

const BodySnapshot* PhysicsReplayBuffer::GetSnapshotByKey(const uint32_t key, int playStep) const
{
	// ステップが無効な場合リターン
	if (!IsValidStepNumber(playStep)) return nullptr;

	// 引数Stepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(playStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return nullptr;

	// インデックスのスナップショットを取得
	auto& snapShots = m_stepRecords[recordIndex].m_snapshots;

	// データを取得
	auto it = snapShots.find(key);
	if (it != snapShots.end())
	{
		return &it->second;
	}
	// 見つからなければ空で返して通知
	else
	{
		// DEBUG
		// 通知
		KdDebugGUI::Instance().AddLog(LogSheet::System, "StepRecords : %d,%dが見つかりませんでした\n", playStep, key);

		// 返却
		return nullptr;
	}
}

bool PhysicsReplayBuffer::IsEventsDispatched(int playStep) const
{
	// ステップが無効な場合リターン
	if (!IsValidStepNumber(playStep)) return true;

	// 引数Stepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(playStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return true;

	// DEBUG
	if (m_stepRecords[recordIndex].m_isEventDispatched) KdDebugGUI::Instance().AddLog(LogSheet::System, "AlreadyDispatched\n");

	return m_stepRecords[recordIndex].m_isEventDispatched;
}

void PhysicsReplayBuffer::DispatchEvents(int playStep)
{
	// ステップが無効な場合リターン
	if (!IsValidStepNumber(playStep)) return;

	// 引数Stepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(playStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return;

	// イベントを取得
	auto& events = m_stepRecords[recordIndex].m_events;

	// イベントを再生
	for (const auto& playEvent : events)
	{
		// 存在を確認し実行
		if (playEvent)
		{
			playEvent();
		}
	}
	// 再度呼ばれないように消しておく
	events.clear();
	// イベントが再生済みであることを確認
	m_stepRecords[recordIndex].m_isEventDispatched = true;
}

int PhysicsReplayBuffer::GetFallenPinCount(int playStep) const
{
	// ステップが無効な場合リターン
	if (!IsValidStepNumber(playStep)) return -1;

	// 引数Stepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(playStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return -1;

	// このStepでのピンを取得
	auto& pinFallen = m_stepRecords[recordIndex].m_isPinFallen;

	// カウント用
	int count = 0;

	// そのステップ番号の情報を見て倒れを確認
	for (auto& pin : pinFallen)
	{
		if (pin)
		{
			count++;
		}
	}

	// 返却
	return count;
}

bool PhysicsReplayBuffer::GetIsPinFallen(int playStep, int index) const
{
	// インデックスが無効の場合リターン
	if (index < 0 || index >= BowlingSystemConsts::PinCount) return false;

	// ステップが無効な場合もリターン
	if (!IsValidStepNumber(playStep)) return false;

	// 引数Stepから記録インデックスの何番目なのかを確認
	const int recordIndex = CalcStepRecordIndex(playStep);
	if (recordIndex < 0 || recordIndex >= static_cast<int>(m_stepRecords.size())) return false;

	// このStepでのピンを取得
	auto& pinFallen = m_stepRecords[recordIndex].m_isPinFallen;

	// インデックス番目のフラグを返却
	return pinFallen[index];
}

bool PhysicsReplayBuffer::IsValidStepNumber(int step) const
{
	// StepがbaseStep以上・recordStep以下なら有効
	return step >= m_baseStep && step <= m_recordStep;
}