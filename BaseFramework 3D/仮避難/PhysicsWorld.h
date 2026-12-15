#pragma once
#include "GameContactListener.h"
#include "PhysicsLayer.h"

// Jolt の物理システム1つぶん（メインワールド、または裏シミュレーション用ワールド）を管理する
class PhysicsWorld
{
public:

	PhysicsWorld() = default;
	~PhysicsWorld() { Release(); }

	// コピー禁止（物理システムを所有しているため）
	PhysicsWorld(const PhysicsWorld&) = delete;
	PhysicsWorld& operator=(const PhysicsWorld&) = delete;

	// --- 初期化・更新・解放 ---
	// isSimulationOnly: true にすると裏シミュレーション用の軽量設定（SE・エフェクト用のメインリスナーを使わない等）にできる
	void Init(bool isSimulationOnly = false);
	void Update(float deltaTime, JPH::JobSystem* jobSystem);
	void Release();

	// ブロードフェーズのツリー構造を最適化（全ボディ追加後に呼ぶ）
	void OptimizeBroadPhase()
	{
		if (m_physicsSystem) m_physicsSystem->OptimizeBroadPhase();
	}

	// メインワールドのボディを静止障害物（Static）として BodyID 維持のまま複製する
	bool CopyBodyAsStaticFromMainWorld(const JPH::BodyID& srcBodyID);

	// --- アクセス ---
	JPH::PhysicsSystem& GetSystem() { return *m_physicsSystem; }
	JPH::BodyInterface& GetBodyInterface() { return m_physicsSystem->GetBodyInterface(); }

	// --- リスナー ---
	// 任意のリスナーに差し替えたい場合用（シミュレーション専用の接触検知など）
	void SetContactListener(JPH::ContactListener* listener)
	{
		if (m_physicsSystem) m_physicsSystem->SetContactListener(listener);
	}

private:

	// 既存のレイヤーインターフェース・フィルターを各ワールドごとに保持
	// （物理システムが参照するので、物理システムより先に宣言する＝後に破棄される）
	BPLayerInterfaceImpl              m_BPLayerInterface;
	ObjectVsBroadPhaseLayerFilterImpl m_objectVsBroadPhaseLayerFilter;
	ObjectLayerPairFilterImpl         m_objectLayerPairFilter;

	// メインワールド用のコンタクトリスナー
	GameContactListener               m_contactListener;

	std::unique_ptr<JPH::TempAllocatorImpl> m_tempAllocator;
	std::unique_ptr<JPH::PhysicsSystem>     m_physicsSystem;
};