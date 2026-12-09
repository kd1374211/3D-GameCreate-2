#pragma once
#include "../../Const/PinTypes.h"

class PinBase;
struct LanePinData;
class PhysicsWorld;

class PinHandler
{
public:

	PinHandler() = default;
	~PinHandler() { Release(); }

	// --- 初期化・ピンプール ---
	void Init();															// 初期化
	void InitAsSimulationClone(const PinHandler& srcPinHandler, PhysicsWorld* simWorld);	// 裏シミュレーション用のクローンとして初期化
	void CreatePinPool(PinType type, size_t amount);						// ピンプールに必要な量だけ追加

	// --- ハンドラークローンの作成 ---
	std::shared_ptr<PinHandler> CreateSimulationClone(PhysicsWorld* simWorld) const;

	// --- ピンの召喚・非活性化 ---
	void SpawnPinsForThisFrame(const std::vector<LanePinData>& pinsToSpawn);		// このフレームのピンを召喚
	void CheckAndResetRemainingPins(const std::vector<LanePinData>& pinsToSpawn);	// 残ったピンを再配置＆倒れたピンをリストから除外
	void DespawnAllPins();															// 現在アクティブなピンを全て非活性化

	// --- ピンの状態確認 ---
	int GetFallenPinCount() const;			// 倒れたピン数を取得
	bool CheckIsAllPinsFallen() const;		// 全部のピンが倒れたかを確認
	bool CheckIsAnyPinMoving() const;		// 動いているピンがあるかの確認

	// --- ピンの操作 ---
	//void ActivateBody();					// 現在使用中のピンの物理挙動をオン
	void SetIsCheckFallen(bool flg);		// 各ピンの倒れチェックフラグ切り替え

	// --- 取得 ---
	const JPH::BodyID& GetBodyID(int index) const;	// BodyID取得（無効な場合は無効な BodyID を返す）
	const std::vector<std::shared_ptr<PinBase>>& GetActivePins() const { return m_activePins; }

private:

	// ピンの削除と物理の開放
	void Release();

	// 特定の位置に特定のピンを召喚
	void SpawnPin(PinType type, Math::Vector3 startPos, int pinIndex);

	// ピンプールから未使用のピンを取得
	std::shared_ptr<PinBase> GetUnusedPin(PinType type);

	// ピンプール
	std::array<std::vector<std::shared_ptr<PinBase>>, static_cast<size_t>(PinType::Number)> m_pinPool;

	// 現在アクティブなピンのリスト
	std::vector<std::shared_ptr<PinBase>> m_activePins;
};