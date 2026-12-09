#include "CharaHandler.h"
#include "../../Scene/SceneManager.h"
#include "../../GameObject/BowlingBall/BowlingBall.h"
#include "../../Physics/PhysicsManager.h"
#include "../../Physics/PhysicsWorld.h"

void CharaHandler::Init()
{
	// ボール召喚
	m_playerBall = std::make_shared<BowlingBall>();
	m_playerBall->Init(CharaHandlerConsts::BowlingBallRadius);
	SCENEMGR.AddObject(m_playerBall);
}

void CharaHandler::InitAsSimulationClone(const CharaHandler& srcCharaHandler, PhysicsWorld* simWorld)
{
	// メインのプレイヤーボールを取得）
	if (const auto& srcBall = srcCharaHandler.GetPlayerBall())
	{
		// クローン生成（SCENEMGR.AddObject は呼ばない）
		auto spCloneBall = srcBall->CreateSimulationClone(simWorld);
		if (!spCloneBall) return;

		// クローン側のメンバに保持（CharaHandler の既存メンバ変数名に合わせて代入）
		m_playerBall = spCloneBall;
	}
}

std::shared_ptr<CharaHandler> CharaHandler::CreateSimulationClone(PhysicsWorld* simWorld) const
{
	auto clone = std::make_shared<CharaHandler>();
	clone->InitAsSimulationClone(*this, simWorld);
	return clone;
}

void CharaHandler::SetNextThrow(const Math::Vector3& pos, const Math::Vector3& rot)
{
	// ボールリスポーン（内部でリセットも行われる）
	if (m_playerBall)
	{
		m_playerBall->Respawn(pos, rot);
	}

	// 投球後フラグをリセット
	m_isBallThrown = false;
}

void CharaHandler::CheckBallThrow()
{
	// 投球後フラグがオンなら何もしない
	if (m_isBallThrown || !m_playerBall) return;

	// ボールが投げられたら、投球後フラグをオンにする
	m_isBallThrown = m_playerBall->IsThrown();
}

void CharaHandler::StartThrow()
{
	// プレイヤーを投球可能に
	if (m_playerBall)
	{
		m_playerBall->SetIsInputEnabled(true);
	}
}

void CharaHandler::EndThrow()
{
	// 終了時処理(音を止める)
	if (m_playerBall)
	{
		m_playerBall->EndThrow();
	}
}

const JPH::BodyID& CharaHandler::GetBodyID() const
{
	// ボール未生成の場合は無効な BodyID（デフォルト構築）を返す
	static const JPH::BodyID invalidBodyID;
	return m_playerBall ? m_playerBall->GetBodyID() : invalidBodyID;
}

bool CharaHandler::IsBallRolling() const
{
	return m_playerBall && m_playerBall->IsRolling();
}

void CharaHandler::Release()
{
	// ボールの物理を解放
	if (m_playerBall)
	{
		m_playerBall->SetExpire();
		m_playerBall->ReleasePhysics();
	}
}
