#pragma once
#include "GameContactListener.h"
#include "PhysicsLayer.h"
#include <Jolt/Core/JobSystemSingleThreaded.h>

// Jolt Physics の基礎初期化と、物理ワールドを管理するシングルトン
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

	// --- 物理システムへのアクセス ---
	JPH::PhysicsSystem& GetSystem() { return *m_physicsSystem; }
	JPH::BodyInterface& GetBodyInterface() { return m_physicsSystem->GetBodyInterface(); }

	// ブロードフェーズのツリー構造を最適化（全ボディ追加後に呼ぶ）
	void OptimizeBroadPhase()
	{
		if (m_physicsSystem) m_physicsSystem->OptimizeBroadPhase();
	}

	// --- リスナー ---
	void SetContactListener(JPH::ContactListener* listener)
	{
		if (m_physicsSystem) m_physicsSystem->SetContactListener(listener);
	}

private:

	PhysicsManager() = default;
	~PhysicsManager() = default;

	// レイヤーインターフェース・フィルター
	// （物理システムが参照するため、物理システムより先に宣言する＝後に破棄される）
	BPLayerInterfaceImpl              m_BPLayerInterface;
	ObjectVsBroadPhaseLayerFilterImpl m_objectVsBroadPhaseLayerFilter;
	ObjectLayerPairFilterImpl         m_objectLayerPairFilter;

	// コンタクトリスナー
	GameContactListener               m_contactListener;

	// Jolt コアシステム（物理システムが参照するため、TempAllocator と JobSystem を先に宣言する）
	std::unique_ptr<JPH::TempAllocatorImpl>       m_tempAllocator;
	std::unique_ptr<JPH::JobSystemSingleThreaded> m_jobSystem;
	std::unique_ptr<JPH::PhysicsSystem>           m_physicsSystem;
};

#define PHYSICSMGR PhysicsManager::Instance()