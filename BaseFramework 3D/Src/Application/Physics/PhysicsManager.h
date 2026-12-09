#pragma once
#include "PhysicsWorld.h"
#include <Jolt/Core/JobSystemSingleThreaded.h>	// ★Added

// Jolt Physics の基礎初期化と、メインの物理ワールドを管理するシングルトン
class PhysicsManager
{
public:

	static PhysicsManager& Instance()
	{
		static PhysicsManager instance;
		return instance;
	}

	// コピー・ムーブ禁止
	PhysicsManager(const PhysicsManager&) = delete;
	PhysicsManager& operator=(const PhysicsManager&) = delete;
	PhysicsManager(PhysicsManager&&) = delete;
	PhysicsManager& operator=(PhysicsManager&&) = delete;

	// --- 初期化・更新・解放 ---
	void Init();
	void Update(float deltaTime);
	void Release();

	// --- メインワールドへのアクセス（既存コードとの完全互換） ---
	JPH::PhysicsSystem& GetSystem() { return m_mainWorld.GetSystem(); }
	JPH::BodyInterface& GetBodyInterface() { return m_mainWorld.GetBodyInterface(); }
	PhysicsWorld& GetMainWorld() { return m_mainWorld; }

	// --- 裏シミュレーション用 ---
	// 独立したワールドを生成して返す（Init() の後に呼ぶ。返したワールドは、Release() より先に破棄すること）
	std::unique_ptr<PhysicsWorld> CreateSimulationWorld()
	{
		auto simWorld = std::make_unique<PhysicsWorld>();
		simWorld->Init(true);	// isSimulationOnly = true で初期化
		return simWorld;
	}

	// 裏ワールドで Update を回す際に渡す共有 JobSystem
	JPH::JobSystem* GetJobSystem() { return m_jobSystem.get(); }

private:

	PhysicsManager() = default;
	~PhysicsManager() = default;

	std::unique_ptr<JPH::JobSystemSingleThreaded> m_jobSystem;	// 決定論的再現（完全一致）のためシングルスレッド実行
	PhysicsWorld m_mainWorld;									// 画面に映るメインの物理空間
};

#define PHYSICSMGR PhysicsManager::Instance()