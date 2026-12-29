#include "TPSCamera.h"

// 物理・シーン・ゲームオブジェクト
#include "../../../Physics/PhysicsManager.h"
#include "../../../Scene/SceneManager.h"
#include "../../BowlingBall/BowlingBall.h"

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

	// レイを飛ばす（登録したボディフィルタを使用）
	JPH::RayCastResult hit;
	if (!PHYSICSMGR.GetSystem().GetNarrowPhaseQuery().CastRay(rayCast, hit, {}, {}, *m_hitObjList)) return;

	// 衝突ボディ（Body）を取得
	const JPH::BodyLockRead lock(PHYSICSMGR.GetSystem().GetBodyLockInterface(), hit.mBodyID);
	if (!lock.Succeeded()) return;

	const JPH::Body& body = lock.GetBody();

	// 衝突点の3D座標を取得
	const JPH::RVec3 hitPos = rayCast.GetPointOnRay(hit.mFraction);
	Math::Vector3 hitVec3Pos(hitPos.GetX(), hitPos.GetY(), hitPos.GetZ());

	// ワールド空間での法線（World Space Normal）を取得し、カメラと同方向かを確認
	const JPH::Vec3 surfaceNormal = body.GetWorldSpaceSurfaceNormal(hit.mSubShapeID2, hitPos).Normalized();
	const JPH::Vec3 rayDir = rayCast.mDirection.Normalized();

	// 同じ方向ならカメラを補正する
	if (rayDir.Dot(surfaceNormal) > 0.0f)
	{
		dir.Normalize();
		hitVec3Pos += dir * TPSCameraConsts::WallPushOutDist;
		SetPos(hitVec3Pos);
	}
}