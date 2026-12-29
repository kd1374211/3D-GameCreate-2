#pragma once
#include "PhysicsReplayBuffer.h"

// 物理の先行記録とリプレイ再生の進行・バッファを一括管理するシングルトン
class PhysicsReplayController
{
public:

	static PhysicsReplayController& Instance()
	{
		static PhysicsReplayController instance;
		return instance;
	}

	// コピー・ムーブ禁止
	PhysicsReplayController(const PhysicsReplayController&) = delete;
	PhysicsReplayController& operator=(const PhysicsReplayController&) = delete;
	PhysicsReplayController(PhysicsReplayController&&) = delete;
	PhysicsReplayController& operator=(PhysicsReplayController&&) = delete;

	// --- リプレイ記録モード ---
	// 状態が切り替わったときに自動で Reset() を呼ぶ
	void SetRecordingMode(bool isRecording);
	bool IsRecordingMode() const { return m_isRecording; }

	// 投球開始時に呼ぶ。次のフレームの先頭（TryStartRecording）で記録モードをオンにし、物理を加速させる
	void RequestStartRecording();
	bool IsStartRequested() const { return m_isStartRequested; }

	// PreUpdate の先頭（CalcStepThisFrame の直前）で呼ぶ。
	// 開始予約済みなら、記録モードをオンにして物理速度を QuickPhysicSpeed に切り替える
	void TryStartRecording();

	// 先行記録側が終わったときに呼ぶ。再生側が最後まで走り切ったタイミングで自動終了させる
	void RequestFinishRecording();
	bool IsFinishRequested() const { return m_isFinishRequested; }

	// 次投球・次レーン・シーン終了などの移行時に呼ぶ。
	// このフレームの PostUpdate 末尾（TryFinishRecording）で必ず復元・終了させる
	void RequestTransitionFinish();
	bool IsTransitionRequested() const { return m_isTransitionRequested; }

	// PostUpdate の末尾で呼ぶ。
	// 移行予約済み、または終了予約済みかつ再生が追いついていれば、
	// accumulator を引き継いだ上で復元・リセットして記録モードをオフにする
	void TryFinishRecording();

	// --- 再生時間の計算（計算のみ） ---
	void CalcPlayStepThisFrame(float deltaGameTime);

	// 計算後の再生ステップが記録ステップを追い越す場合、足りない物理ステップ数を返す
	int GetRequiredPhysicsSteps(int plannedPhysicsSteps) const;

	// リセット
	void Reset();

	// --- 先行記録側（JoltUpdate ループで使用） ---
	bool CanRecordMore() const { return m_buffer.CanRecordMore(m_playStep); }
	bool IsPlayCaughtUp() const { return m_buffer.IsCaughtUp(m_playStep); }
	void AdvanceRecordStep() { m_buffer.AdvanceRecordStep(); }
	void RecordSnapshot(const JPH::BodyID& id, const BodySnapshot& snapshot) { if (IsRecordingMode()) m_buffer.RecordSnapshot(id, snapshot); }
	void PushEvent(std::function<void()> event) { if (IsRecordingMode()) m_buffer.PushEvent(std::move(event)); }
	void RecordIsPinFallen(int index, bool isFallen) { if (IsRecordingMode()) m_buffer.RecordIsPinFallen(index, isFallen); }

	// --- 再生側（PostUpdate で使用） ---
	// 現在フレームで進める分だけイベントを実行する
	void DispatchPlayEventsAndAdvancePlaySteps();

	// 各オブジェクトが現在の m_playStep のスナップショットを取得する
	const BodySnapshot* GetSnapshotByBodyID(const JPH::BodyID& id) const
	{
		if (IsRecordingMode())
		{
			return m_buffer.GetSnapshotByBodyID(id, m_playStep);
		}
		return nullptr;
	}

	// --- 強制終了時の復元用 ---
	// 倒れたピン数を取得
	int GetFallenPinCnt(int playStep) const { return m_buffer.GetFallenPinCount(playStep); }
	// 特定のピンが倒れているかを取得
	bool GetIsPinFallen(int playStep, int index) const { return m_buffer.GetIsPinFallen(playStep, index); }

	// 復元が必要なオブジェクトが初期化時に登録し、破棄時に解除する
	void RegisterRestoreCallback(const JPH::BodyID& id, std::function<void(const BodySnapshot&)> onRestore);
	void UnregisterRestoreCallback(const JPH::BodyID& id);
	void ClearRestoreCallbacks() { m_restoreCallbacks.clear(); }

	// 登録された全オブジェクトを現在の m_playStep の状態へ復元し、バッファ・記録モードをリセットする
	void RestoreAllAndReset();

	// --- ステップのゲッター ---
	int GetPlayStep() const { return m_playStep; }
	int GetRecordStep() const { return m_buffer.GetRecordStep(); }
	int GetPlayStepThisFrame() const { return m_playStepThisFrame; }
	float GetPlayAccumTime() const { return m_playAccumTime; }

private:

	PhysicsReplayController() = default;
	~PhysicsReplayController() = default;

	// クラス内定数
	struct PhysicsReplayControllerConsts
	{
		static constexpr int PlayStartIndex = -1;
	};

	// リプレイデータの倉庫
	PhysicsReplayBuffer m_buffer;

	// 復元対象オブジェクトのコールバック一覧（ConvertBodyIDToKey() の戻り値がキー）
	std::unordered_map<uint32_t, std::function<void(const BodySnapshot&)>> m_restoreCallbacks;

	// リプレイ記録モード中かどうか
	bool m_isRecording = false;

	// 投球実行による記録開始予約フラグ（次フレームの先頭で有効化）
	bool m_isStartRequested = false;

	// 先行記録側が終了済みで、再生側の追いつき完了後に自動で閉じる予約フラグ
	bool m_isFinishRequested = false;

	// 移行（NextThrow / BonusThrow / SetUpLane / End 等）による終了・復元予約フラグ
	bool m_isTransitionRequested = false;

	// 再生用：時間貯金 / このフレームで進めるステップ数 / 現在の再生ステップ番号
	float m_playAccumTime = 0.0f;
	int m_playStepThisFrame = 0;
	int m_playStep = PhysicsReplayControllerConsts::PlayStartIndex;
};

#define REPLAYCONTROL PhysicsReplayController::Instance()