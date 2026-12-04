#include "PhysicsWorld.h"

namespace
{
	// テンポラリアロケータのサイズ（裏シミュレーション用のワールドは控えめ）
	constexpr JPH::uint kTempAllocatorSizeMain = 10 * 1024 * 1024;
	constexpr JPH::uint kTempAllocatorSizeSimulation = 4 * 1024 * 1024;

	// 物理システムの上限
	constexpr JPH::uint kMaxBodies = 1024;
	constexpr JPH::uint kNumBodyMutexes = 0;			// 0 で自動
	constexpr JPH::uint kMaxBodyPairs = 1024;
	constexpr JPH::uint kMaxContactConstraints = 1024;

	// 物理設定
	constexpr float kGravityY = -9.81f;
	constexpr float kMinVelocityForRestitution = 0.25f;
}

void PhysicsWorld::Init(bool isSimulationOnly)
{
	// 既に初期化済みなら何もしない
	if (m_physicsSystem) return;

	// テンポラリアロケータのメモリ割り当て
	m_tempAllocator = std::make_unique<JPH::TempAllocatorImpl>(isSimulationOnly ? kTempAllocatorSizeSimulation : kTempAllocatorSizeMain);

	// 物理システムの作成
	m_physicsSystem = std::make_unique<JPH::PhysicsSystem>();
	m_physicsSystem->Init(
		kMaxBodies,
		kNumBodyMutexes,
		kMaxBodyPairs,
		kMaxContactConstraints,
		m_BPLayerInterface,
		m_objectVsBroadPhaseLayerFilter,
		m_objectLayerPairFilter
	);

	// デフォルトの重力を設定
	m_physicsSystem->SetGravity(JPH::Vec3(0.0f, kGravityY, 0.0f));

	// メインワールドの場合のみ、通常のゲーム用リスナー（SEやエフェクト等）を登録
	if (!isSimulationOnly)
	{
		m_physicsSystem->SetContactListener(&m_contactListener);
	}

	// 各種設定
	JPH::PhysicsSettings settings = m_physicsSystem->GetPhysicsSettings();
	settings.mMinVelocityForRestitution = kMinVelocityForRestitution;
	m_physicsSystem->SetPhysicsSettings(settings);
}

void PhysicsWorld::Update(float deltaTime, JPH::JobSystem* jobSystem)
{
	if (!m_physicsSystem) return;

	const JPH::EPhysicsUpdateError error = m_physicsSystem->Update(deltaTime, 1, m_tempAllocator.get(), jobSystem);

	// 上限の超過などで失敗した場合は、ログに出す
	if (error != JPH::EPhysicsUpdateError::None)
	{
		JPH::Trace("PhysicsWorld::Update failed (error flags: %d)", static_cast<int>(error));
	}
}

void PhysicsWorld::Release()
{
	// 物理システムが、テンポラリアロケータを使うので、先に物理システムを解放する
	m_physicsSystem.reset();
	m_tempAllocator.reset();
}