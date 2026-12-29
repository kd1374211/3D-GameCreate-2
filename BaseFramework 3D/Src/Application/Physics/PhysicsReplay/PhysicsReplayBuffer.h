#pragma once
#include <variant>
#include "../../Const/BowlingSystemConst.h"

// 追加データなし
struct EmptyExtra {};

// MovingTerrain 用の復元データ
struct MovingTerrainExtra
{
	bool m_isWait = false;
	float m_waitTime = 0.0f;
	float m_progress = 0.0f;
	int m_currentPointIndex = 0;
};

// RotatingTerrain 用の復元データ
struct RotatingTerrainExtra
{
	float m_bounceProg = 0.0f;
	float m_progSpeedMulti = 1.0f;
};

// 今後ギミックが増えたら struct を定義してここに並べるだけで拡張可能
using BodyExtraData = std::variant<
	EmptyExtra,
	MovingTerrainExtra,
	RotatingTerrainExtra
>;

// 先行した物理の結果状態
struct BodySnapshot
{
	// 各物理ステータス
	JPH::Vec3 m_pos = JPH::Vec3::sZero();
	JPH::Quat m_rot = JPH::Quat::sIdentity();
	JPH::Vec3 m_linearVel = JPH::Vec3::sZero();
	JPH::Vec3 m_angularVel = JPH::Vec3::sZero();

	// オブジェクト固有の復元用データ
	BodyExtraData m_extra;
};

// 先行した物理のステップごとの結果
struct StepFrame
{
	// bodyID.GetIndexAndSequenceNumber()をキーにしたオブジェクト毎の状態
	std::unordered_map<uint32_t, BodySnapshot> m_snapshots;

	// このStepで起きたイベント（GameContactListenerから通知）
	std::vector<std::function<void()>> m_events;
	bool m_isEventDispatched = false;

	// 各ピンの倒れ情報
	bool m_isPinFallen[BowlingSystemConsts::PinCount] = {};
};

// 受け取ったBodyIDをキーに変換
inline uint32_t ConvertBodyIDToKey(const JPH::BodyID& id) { return id.GetIndexAndSequenceNumber(); }

class PhysicsReplayBuffer
{
public:

	PhysicsReplayBuffer() { Clear(); }
	~PhysicsReplayBuffer() {}

	// 前の溜まったログをリセット
	void Clear();

	// 先行ステップ確認
	bool CanRecordMore(int playStep) const { return (m_recordStep - playStep) < PhysicsReplayBufferConsts::MaxLookAheadSteps; }
	// 再生ステップが最後の有効ステップに到達したか
	bool IsCaughtUp(int playStep) const { return playStep >= m_recordStep; }

	// 記録ステップ番号の更新
	void AdvanceRecordStep();
	// 実行ステップの更新とデータの削除
	void AdvanceBaseStep();

	// 記録
	void RecordSnapshot(const JPH::BodyID& id, const BodySnapshot& snapshot);
	void PushEvent(std::function<void()> event);
	void RecordIsPinFallen(int index, bool isFallen);

	// 記録の取得・実行
	const BodySnapshot* GetSnapshotByBodyID(const JPH::BodyID& id, int playStep)const;
	const BodySnapshot* GetSnapshotByKey(const uint32_t key, int playStep)const;
	bool IsEventsDispatched(int playStep)const;
	void DispatchEvents(int playStep);
	int GetFallenPinCount(int playStep) const;

	// 強制終了時の状態を復元
	bool GetIsPinFallen(int playStep, int index)const;

	// 現在の記録ステップ番号を取得
	int GetRecordStep() const { return m_recordStep; }

private:

	// クラス内定数
	struct PhysicsReplayBufferConsts
	{
		// 物理が先行する最大ステップ数
		static constexpr int MaxLookAheadSteps = 300;

		// 記録の開始index
		static constexpr int StartIndex = -1;
	};

	// Step番号からデータの何番目なのかを確認
	const int CalcStepRecordIndex(int step) const { return step - m_baseStep; }

	// Step番号の有効確認
	bool IsValidStepNumber(int step) const;

	// Step結果保持用
	std::deque<StepFrame> m_stepRecords;
	// 現在の記録の先頭Step番号
	int m_baseStep = PhysicsReplayBufferConsts::StartIndex;

	// 物理の記録Step番号
	int m_recordStep = PhysicsReplayBufferConsts::StartIndex;
};