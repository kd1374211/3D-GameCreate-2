#include "TPSCamera.h"

// 物理・シーン・ゲームオブジェクト
#include "../../../Physics/PhysicsManager.h"
#include "../../../Physics/PhysicsReplay/PhysicsReplayController.h"
#include "../../../Scene/SceneManager.h"
#include "../../BowlingBall/BowlingBall.h"

namespace
{
	// 記録モード中の通常レイキャストで Kinematic を除外するフィルタ
	class StaticOnlyBodyFilter : public JPH::BodyFilter
	{
	public:
		explicit StaticOnlyBodyFilter(const JPH::BodyFilter* baseFilter) : m_baseFilter(baseFilter) {}

		bool ShouldCollide(const JPH::BodyID& inBodyID) const override
		{
			if (m_baseFilter && !m_baseFilter->ShouldCollide(inBodyID)) return false;
			return true;
		}

		bool ShouldCollideLocked(const JPH::Body& inBody) const override
		{
			// Kinematic は後段で過去スナップショットから個別に判定するためここでは除外
			if (inBody.GetMotionType() == JPH::EMotionType::Kinematic) return false;
			if (m_baseFilter && !m_baseFilter->ShouldCollideLocked(inBody)) return false;
			return true;
		}

	private:
		const JPH::BodyFilter* m_baseFilter = nullptr;
	};
}

// ============================================================
// 基本サイクル
// ============================================================

void TPSCamera::Init()
{
	// 親クラスの初期化呼び出し
	CameraBase::Init();

	// ピボットから見たカメラの位置
	m_mLocalPos = Math::Matrix::CreateTranslation(0.0f, TPSCameraConsts::LocalPosY, TPSCameraConsts::LocalPosZ);

	// 見下ろし
	m_mLocalRot = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(TPSCameraConsts::LookDownAngleDeg));
}

void TPSCamera::PostUpdate()
{
	// 有効でないならリターン
	if (!m_isDefault) return;

	// ゲームデルタ取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// ターゲットがいれば、ピボット位置を更新
	const auto spTarget = m_wpTarget.lock();
	Math::Vector3 targetDrawPos = Math::Vector3::Zero;
	const Math::Vector3* pTargetPos = nullptr;
	if (spTarget)
	{
		// プレイヤー（ボール）なら、補間済みの描画座標を追う。それ以外は、現在座標を追う
		const auto spPlayer = std::dynamic_pointer_cast<BowlingBall>(spTarget);
		targetDrawPos = spPlayer ? spPlayer->GetPrevDrawPos() : spTarget->GetPos();
		pTargetPos = &targetDrawPos;
		UpdatePivotPos(targetDrawPos, gameDt);
	}

	// カメラの回転（ロックされていなければマウス操作で角度を更新）
	if (!m_isCamLocked)
	{
		UpdateRotateYOnlyByMouse();
	}

	m_mRotation = GetRotationMatrix();

	// 距離マルチからLocalPos再設定
	m_mLocalPos = Math::Matrix::CreateTranslation(0.0f, TPSCameraConsts::LocalPosY * m_camDistMulti, TPSCameraConsts::LocalPosZ * m_camDistMulti);

	// ピボットを中心に、カメラ自身の向きと距離を適用
	m_mWorld = m_mLocalPos * m_mLocalRot * m_mRotation * Math::Matrix::CreateTranslation(m_currentPivotPos);

	// 壁にめり込んでいたら補正
	CorrectPosByWall(pTargetPos);

	// DEBUG
	if (pTargetPos)
	{
		KdDebugGUI::Instance().Watch(LogSheet::System, "CamDist", "%.2f", Math::Vector3::Distance(*pTargetPos, m_currentPivotPos));
	}

	// DEBUG
	// 対象の位置
	KdDebugGUI::Instance().Watch(LogSheet::Simulation, "TargetPos", "%.2f,%.2f,%.2f", targetDrawPos.x, targetDrawPos.y, targetDrawPos.z);
}

void TPSCamera::SetPivotToCurrentTarget()
{
	if (const auto spTarget = m_wpTarget.lock())
	{
		m_currentPivotPos = spTarget->GetPos();
	}
}

// ============================================================
// ピボット・補正
// ============================================================

void TPSCamera::UpdatePivotPos(const Math::Vector3& goalPos, float gameDt)
{
	// 現在のピボット位置から目標位置への差分ベクトルを、補間係数ぶん進める
	const Math::Vector3 distToTarget = goalPos - m_currentPivotPos;
	const float lerp = 1.0f - std::exp(-TPSCameraConsts::LerpSpeed * gameDt);
	m_currentPivotPos += distToTarget * lerp;

	// ピボット距離の補正
	Math::Vector3 diff = goalPos - m_currentPivotPos;
	const float distance = diff.Length();

	if (distance > TPSCameraConsts::MaxDistance)
	{
		// 最大を超えたら最大に補正する
		diff.Normalize();
		m_currentPivotPos = goalPos - (diff * TPSCameraConsts::MaxDistance);
	}
	else if (distance < TPSCameraConsts::MinDistance)
	{
		// 最小を下回ったら一致させる
		m_currentPivotPos = goalPos;
	}
}

void TPSCamera::CorrectPosByWall(const Math::Vector3* pTargetPos)
{
	// レイの発射方向を設定（ターゲットがいなければ真下）
	const Math::Vector3 currentPos = GetPos();
	Math::Vector3 dir = Math::Vector3::Down;
	if (pTargetPos)
	{
		Math::Vector3 targetPos = *pTargetPos;
		targetPos.y += TPSCameraConsts::RayTargetOffsetY;
		dir = targetPos - currentPos;

		// DEBUG
		// レイターゲット座標表示
		KdDebugGUI::Instance().Watch(LogSheet::System, "Ray TargetPos", "%.2f,%.2f,%.2f", targetPos.x, targetPos.y, targetPos.z);
	}

	// レイを作成
	JPH::RRayCast rayCast;
	rayCast.mOrigin = JPH::RVec3(currentPos.x, currentPos.y, currentPos.z);
	rayCast.mDirection = JPH::RVec3(dir.x, dir.y, dir.z);

	const bool isReplay = REPLAYCONTROL.IsRecordingMode();
	bool hasHit = false;
	JPH::RayCastResult bestHit;
	JPH::RVec3 bestHitPos = JPH::RVec3::sZero();
	JPH::Vec3 bestNormal = JPH::Vec3::sZero();

	// 1. 通常レイキャスト（記録モード中は Kinematic を除外して Static のみ判定）
	JPH::RayCastResult staticHit;
	const StaticOnlyBodyFilter staticFilter(m_hitObjList.get());
	const JPH::BodyFilter& bodyFilter = isReplay ? static_cast<const JPH::BodyFilter&>(staticFilter) : *m_hitObjList;

	if (PHYSICSMGR.GetSystem().GetNarrowPhaseQuery().CastRay(rayCast, staticHit, {}, {}, bodyFilter))
	{
		const JPH::BodyLockRead lock(PHYSICSMGR.GetSystem().GetBodyLockInterface(), staticHit.mBodyID);
		if (lock.Succeeded())
		{
			hasHit = true;
			bestHit = staticHit;
			bestHitPos = rayCast.GetPointOnRay(staticHit.mFraction);
			bestNormal = lock.GetBody().GetWorldSpaceSurfaceNormal(staticHit.mSubShapeID2, bestHitPos).Normalized();
		}
	}

	// 2. 記録モード中：Kinematic は PlayStep 時のスナップショット位置・回転で個別にキャスト
	if (isReplay)
	{
		JPH::BodyIDVector bodyIDs;
		PHYSICSMGR.GetSystem().GetBodies(bodyIDs);

		const auto& lockInterface = PHYSICSMGR.GetSystem().GetBodyLockInterface();
		for (const JPH::BodyID& bodyID : bodyIDs)
		{
			if (m_hitObjList && !m_hitObjList->ShouldCollide(bodyID)) continue;

			const JPH::BodyLockRead lock(lockInterface, bodyID);
			if (!lock.Succeeded()) continue;

			const JPH::Body& body = lock.GetBody();
			if (body.GetMotionType() != JPH::EMotionType::Kinematic) continue;

			// 過去（PlayStep）のスナップショットを取得
			const BodySnapshot* snap = REPLAYCONTROL.GetSnapshotByBodyID(bodyID);
			if (!snap) continue;

			// スナップショットの位置・回転で TransformedShape を構築
			const JPH::TransformedShape transformedShape(
				JPH::RVec3(snap->m_pos),
				snap->m_rot,
				body.GetShape(),
				bodyID
			);

			JPH::RayCastResult kinHit;
			if (transformedShape.CastRay(rayCast, kinHit))
			{
				if (!hasHit || kinHit.mFraction < bestHit.mFraction)
				{
					hasHit = true;
					bestHit = kinHit;
					bestHitPos = rayCast.GetPointOnRay(kinHit.mFraction);
					bestNormal = transformedShape.GetWorldSpaceSurfaceNormal(kinHit.mSubShapeID2, bestHitPos).Normalized();
				}
			}
		}
	}

	if (!hasHit) return;

	// ワールド空間での法線（World Space Normal）を取得し、カメラと同方向かを確認
	const JPH::Vec3 rayDir = rayCast.mDirection.Normalized();

	// 同じ方向ならカメラを補正する
	if (rayDir.Dot(bestNormal) > 0.0f)
	{
		Math::Vector3 hitVec3Pos(bestHitPos.GetX(), bestHitPos.GetY(), bestHitPos.GetZ());
		dir.Normalize();
		hitVec3Pos += dir * TPSCameraConsts::WallPushOutDist;
		SetPos(hitVec3Pos);
	}
}
