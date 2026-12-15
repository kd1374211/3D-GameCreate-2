#include "PhysicsManager.h"

// 定数
#include "../Const/PhysicsBodyIDs.h"

namespace
{
	// テンポラリアロケータのサイズ
	constexpr JPH::uint kTempAllocatorSize = 10 * 1024 * 1024;

	// 物理システムの上限
	constexpr JPH::uint kMaxBodies = PhysicsBodyIDs::kMaxBodyCount;	// 固定の BodyID の範囲と共通
	constexpr JPH::uint kNumBodyMutexes = 0;							// 0 で自動
	constexpr JPH::uint kMaxBodyPairs = 1024;
	constexpr JPH::uint kMaxContactConstraints = 1024;

	// 物理設定
	constexpr float kGravityY = -9.81f;
	constexpr float kMinVelocityForRestitution = 0.25f;

	// Jolt のログ出力
	void TraceImpl(const char* inFMT, ...)
	{
		va_list list;
		va_start(list, inFMT);
		char buffer[1024];
		vsnprintf(buffer, sizeof(buffer), inFMT, list);
		va_end(list);
		std::cerr << buffer << std::endl;
	}

#ifdef JPH_ENABLE_ASSERTS
	// Jolt のアサート失敗時の出力（true を返すとデバッガで停止する）
	bool AssertFailedImpl(const char* inExpression, const char* inMessage, const char* inFile, JPH::uint inLine)
	{
		std::cerr << inFile << ":" << inLine << ": (" << inExpression << ") " << (inMessage != nullptr ? inMessage : "") << std::endl;
		return true;
	}
#endif
}

void PhysicsManager::Init()
{
	// 既に初期化済みなら何もしない
	if (m_physicsSystem) return;

	// 1. プロセス全体で1回だけ行う Jolt の基礎初期化
	JPH::Trace = TraceImpl;
	JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;)

		JPH::RegisterDefaultAllocator();
	JPH::Factory::sInstance = new JPH::Factory();
	JPH::RegisterTypes();

	// 2. テンポラリアロケータ・JobSystem の作成
	m_tempAllocator = std::make_unique<JPH::TempAllocatorImpl>(kTempAllocatorSize);
	m_jobSystem = std::make_unique<JPH::JobSystemSingleThreaded>(JPH::cMaxPhysicsJobs);

	// 3. 物理システムの作成・初期化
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

	// コンタクトリスナーを登録
	m_physicsSystem->SetContactListener(&m_contactListener);

	// 各種設定
	JPH::PhysicsSettings settings = m_physicsSystem->GetPhysicsSettings();
	settings.mMinVelocityForRestitution = kMinVelocityForRestitution;
	m_physicsSystem->SetPhysicsSettings(settings);
}

void PhysicsManager::Update(float deltaTime)
{
	if (!m_physicsSystem) return;

	const JPH::EPhysicsUpdateError error = m_physicsSystem->Update(deltaTime, 1, m_tempAllocator.get(), m_jobSystem.get());

	// 上限の超過などで失敗した場合は、ログに出す
	if (error != JPH::EPhysicsUpdateError::None)
	{
		JPH::Trace("PhysicsManager::Update failed (error flags: %d)", static_cast<int>(error));
	}

	// 物理ステップ中に溜まった接触イベントを、メインスレッドから通知する
	m_contactListener.DispatchEvents();
}

void PhysicsManager::Release()
{
	// 物理システムが TempAllocator と JobSystem を参照しているため、初期化の逆順で解放する
	m_physicsSystem.reset();
	m_jobSystem.reset();
	m_tempAllocator.reset();

	if (JPH::Factory::sInstance)
	{
		JPH::UnregisterTypes();
		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;
	}
}