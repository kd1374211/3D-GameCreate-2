#pragma once
#include "../../Physics/PhysicsLayer.h"
#include "../../Const/PhysicsBodyIDs.h"

class PhysicsWorld;

// 物理ボディの初期化内容
struct PhysicsInitData
{
	// 基本
	Math::Vector3 pos = Math::Vector3::Zero;							// 座標
	Math::Quaternion rot = Math::Quaternion::Identity;					// 回転
	Math::Vector3 scale = Math::Vector3::One;							// 拡縮
	JPH::EMotionType motionType = JPH::EMotionType::Dynamic;			// 動的か静的か
	JPH::EMotionQuality motionQuality = JPH::EMotionQuality::Discrete;	// モーションクオリティ
	JPH::ObjectLayer layer = Layers::NUM_LAYERS;						// レイヤー
	bool isStatic = false;												// 静的かどうか
	bool isSensor = false;												// センサーのみかどうか（当たり判定があるか）
	bool allowSleeping = true;											// スリープ（静止時の休止）を許可するか
	JPH::BodyID bodyID;													// ボディ ID

	// 回転ギミック用
	Math::Vector3 rotPivotOffset = Math::Vector3::Zero;					// 回転軸のモデルからの距離

	// 物理
	float mass = 1.0f;													// 質量
	float friction = 0.5f;												// 摩擦力
	float restitution = 0.5f;											// 反発力

	// 減衰
	float linearDamping = 0.1f;											// 線形抵抗
	float angularDamping = 0.1f;										// 角度抵抗

	// ユーザーデータ
	uint64_t userData = 0;												// ユーザーデータ
};

// 地形用の物理マテリアル
class TerrainPhysicsMaterial : public JPH::PhysicsMaterialSimple
{
public:
	TerrainPhysicsMaterial(const std::string& inName, JPH::ColorArg inColor, float inRestitution, float inFriction, float inRollingResistance)
		: JPH::PhysicsMaterialSimple(inName, inColor)
		, m_restitution(inRestitution)
		, m_friction(inFriction)
		, m_rollingResistance(inRollingResistance)
	{}

	float GetRestitution() const { return m_restitution; }
	float GetFriction() const { return m_friction; }
	float GetRollingResistance() const { return m_rollingResistance; }

private:
	float m_restitution = 0.0f;
	float m_friction = 0.2f;
	float m_rollingResistance = 0.0f;
};

class PhysicsComponent
{
public:

	PhysicsComponent() = default;
	~PhysicsComponent() { Release(); }

	// コピー禁止（デストラクタでボディを破棄するため、コピーすると二重破棄になる）
	PhysicsComponent(const PhysicsComponent&) = delete;
	PhysicsComponent& operator=(const PhysicsComponent&) = delete;

	// --- 初期化（形状別） ---
	bool InitTerrainModel(const std::string& path, PhysicsInitData initData);		// マテリアル付きのモデルInit
	bool Init(const std::string& path, PhysicsInitData initData);					// マテリアル無しのモデルInit
	void Init(float radius, PhysicsInitData initData);								// 球体型Init
	void Init(const Math::Vector3& halfExtents, const PhysicsInitData& initData);	// 箱型Init

	// --- メインワールドの既存ボディから BodyID を維持したまま指定ワールドへ複製する初期化 ---
	bool InitCopyFromMainWorld(const JPH::BodyID& srcBodyID, PhysicsWorld* targetWorld, uint64_t userData = 0, bool forceStatic = false);

	// --- ステータスの設定 ---
	void SetFriction(float friction);						// 摩擦力
	void SetRestitution(float restitution);					// 反発力
	void SetDamping(float linearDamp, float angularDamp);	// 抵抗

	// --- シミュレーション用フラグの設定・取得 ---
	void SetIsSimulation(bool flg) { m_isSimulation = flg; }
	bool IsSimulation() const { return m_isSimulation; }

	// --- 位置・回転・速度の操作 ---
	void SetPosition(const JPH::RVec3& pos);				// 座標
	void SetRotation(const JPH::Quat& rotation);			// 回転
	void SetPositionAndRotation(const JPH::RVec3& pos, const JPH::Quat& rotation);	// 座標と回転を同時に設定（別々に設定すると、前の回転の影響で誤差が出る）
	void SetLinearVelocity(const JPH::Vec3& newVel);		// 線形速度を変更する
	void SetAngularVelocity(const JPH::Vec3& newVel);		// 角速度を変更する
	void AddImpulse(const JPH::Vec3& inForce);				// 力を加える（転がす）

	// --- Jolt世界の操作 ---
	void ActivateBody();									// 活性化
	void DeactivateBody();									// 非活性化
	bool IsActive() const;									// 活性化しているか
	void RemoveBody() const;								// 世界から削除（当たり判定ごと操作したい時）
	void AddBody() const;									// 世界に再追加
	void DestroyBody() { Release(); }						// ボディを破棄する（同じ ID でボディを作り直す前に呼ぶ）

	// --- 同期 ---
	void Sync(Math::Vector3& outPos, Math::Quaternion& outRot);	// Jolt世界の座標・回転を、ゲーム側に同期させる

	// --- ゲッター ---
	float GetMass() const;									// 質量
	JPH::Vec3 GetPosition() const;							// 座標
	JPH::Quat GetRotation() const;							// 回転
	JPH::Vec3 GetLinearVelocity() const;					// 線形速度
	JPH::Vec3 GetAngularVelocity() const;					// 角速度
	const JPH::BodyID& GetBodyID() const { return m_bodyID; }	// 物理BodyID

	// DEBUG
	// 召喚したボディのIDをログに追加
	void AddLogBodyID(const std::string& name) const;

private:

	// 破棄
	void Release();

	// ボディを持っているか
	bool IsBodyValid() const { return !m_bodyID.IsInvalid(); }

	// 操作対象の物理ワールドを取得（未指定時はメインワールド）
	PhysicsWorld& GetTargetWorld() const;

	JPH::BodyID m_bodyID;		// ボディID
	bool m_isStatic = false;	// 静的かどうか

	// 所属する物理ワールド（nullptr の場合はメインワールド）とシミュレーションフラグ
	PhysicsWorld* m_pWorld = nullptr;
	bool m_isSimulation = false;
};