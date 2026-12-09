#pragma once

class BowlingBall;
class PinBase;

// 接触イベント（コールバックの時点の値を保存して、ステップ後に通知する）
struct GameContactEvent
{
	enum class Type : uint8_t
	{
		TerrainBallAdded,		// 地形 & ボール（接触した瞬間）
		TerrainBallPersisted,	// 地形 & ボール（接触し続けている間）
		AreaBallAdded,			// ゴール・加速エリア & ボール（接触した瞬間）
		AreaBallPersisted,		// ゴール・加速エリア & ボール（接触し続けている間）
		BallPinAdded,			// ボール & ピン
		PinPinAdded				// ピン & ピン（連鎖ヒット）
	};

	Type type = Type::TerrainBallAdded;

	// 並べ替え用のキー（ログ出力用）
	uint32_t bodyID1 = 0;
	uint32_t bodyID2 = 0;
	uint32_t subShapeID1 = 0;
	uint32_t subShapeID2 = 0;

	// 通知先
	BowlingBall* ball = nullptr;
	PinBase* pin1 = nullptr;
	PinBase* pin2 = nullptr;

	// 通知する内容（接触した時点の値）
	JPH::ObjectLayer layer = 0;
	const char* materialName = nullptr;
	bool hasRollingResistance = false;
	float rollingResistance = 0.0f;
	JPH::Vec3 velocity1 = JPH::Vec3::sZero();	// 1側のボディの速度
	JPH::Vec3 velocity2 = JPH::Vec3::sZero();	// 2側のボディの速度
	JPH::Vec3 position = JPH::Vec3::sZero();	// 接触位置
	JPH::Vec3 normal = JPH::Vec3::sZero();		// 法線（1側 -> 2側）
};

// ゲーム用の接触リスナー（Jolt から自動で呼ばれる）
// コールバックは、物理ステップ中に複数のスレッドから呼ばれる可能性がある。
// そのため、コールバックでは「接触設定の上書き」と「接触イベントを溜めること」だけを行い、
// ゲームオブジェクトへの通知は、ステップ後に DispatchEvents() で、メインスレッドから決まった順番で行う
class GameContactListener : public JPH::ContactListener
{
public:

	// 2つの物体が接触した瞬間に Jolt から自動で呼ばれる
	void OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override;

	// 2つの物体が接触し続けている間に Jolt から自動で呼ばれる
	void OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override;

	// そもそも当たっていないことにしたい場合
	JPH::ValidateResult OnContactValidate(const JPH::Body& inBody1, const JPH::Body& inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult& inCollisionResult) override;

	// 溜まった接触イベントを、決まった順番でゲームオブジェクトに通知する（メインスレッドで、物理ステップの直後に呼ぶ）
	void DispatchEvents();

private:

	// イベントを溜める（複数スレッドから呼ばれる）
	void PushEvent(const GameContactEvent& contactEvent);

	std::mutex m_eventMutex;
	std::vector<GameContactEvent> m_events;				// コールバックで溜めるイベント
	std::vector<GameContactEvent> m_dispatchEvents;		// 通知用（容量を再利用する）
};