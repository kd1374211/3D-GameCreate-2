#include "PhysicsManager.h"

namespace
{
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
	if (m_jobSystem) return;

	// 1. プロセス全体で1回だけ行う Jolt の基礎初期化
	JPH::Trace = TraceImpl;
	JPH_IF_ENABLE_ASSERTS(JPH::AssertFailed = AssertFailedImpl;)

		JPH::RegisterDefaultAllocator();
	JPH::Factory::sInstance = new JPH::Factory();
	JPH::RegisterTypes();

	// 2. スレッドプールの作成（全ワールドで共有する。メインスレッドの分を1つ減らす）
	const unsigned int hardwareThreads = std::thread::hardware_concurrency();
	const int numThreads = (hardwareThreads > 1) ? static_cast<int>(hardwareThreads - 1) : 1;
	m_jobSystem = std::make_unique<JPH::JobSystemThreadPool>(JPH::cMaxPhysicsJobs, JPH::cMaxPhysicsBarriers, numThreads);

	// 3. メインワールドの初期化
	m_mainWorld.Init(false);
}

void PhysicsManager::Update(float deltaTime)
{
	// メインワールドを1ステップ進める
	m_mainWorld.Update(deltaTime, m_jobSystem.get());
}

void PhysicsManager::Release()
{
	// 先にメインワールド（PhysicsSystem / TempAllocator）を解放
	m_mainWorld.Release();

	// 次に共有の JobSystem と Factory を解放（初期化の逆順）
	m_jobSystem.reset();

	if (JPH::Factory::sInstance)
	{
		JPH::UnregisterTypes();
		delete JPH::Factory::sInstance;
		JPH::Factory::sInstance = nullptr;
	}
}