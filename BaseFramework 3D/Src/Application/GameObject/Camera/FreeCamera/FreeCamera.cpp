#include "FreeCamera.h"

// 物理・シーン
#include "../../../Physics/PhysicsManager.h"
#include "../../../Scene/SceneManager.h"
#include "../../../StageManager/StageManager.h"

// ============================================================
// 基本サイクル
// ============================================================

void FreeCamera::Update()
{
	// アクティブじゃないならスキップ
	if (!m_isDefault) return;

	// ゲームDt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	// WASDでカメラ移動
	Math::Vector3 moveDir = Math::Vector3::Zero;
	if (IsKeyDown('W')) moveDir.z += 1.0f;
	if (IsKeyDown('S')) moveDir.z -= 1.0f;
	if (IsKeyDown('A')) moveDir.x -= 1.0f;
	if (IsKeyDown('D')) moveDir.x += 1.0f;
	moveDir.Normalize();

	// SPACEとCONTROLで上下移動（両方押している場合は打ち消し合う）
	float moveDirY = 0.0f;
	if (IsKeyDown(VK_SPACE)) moveDirY += 1.0f;
	if (IsKeyDown(VK_CONTROL)) moveDirY -= 1.0f;

	// 現在の視点に合わせて移動方向を歪める
	moveDir = Math::Vector3::TransformNormal(moveDir, GetRotationMatrix());

	// 上下移動の入力があれば、Yだけ個別に上書きする
	if (moveDirY != 0.0f)
	{
		moveDir.y = moveDirY;
	}

	// 移動量を計算
	m_move = moveDir * FreeCameraConsts::CameraMoveSpeed * gameDt;
}

void FreeCamera::PostUpdate()
{
	if (!m_isDefault) return;

	Math::Vector3 moveDest = GetPos();

	// 1. めり込み解消
	ResolvePenetration(moveDest);

	// 2. 壁ずりしながら移動
	SlideMove(moveDest, m_move);

	// 移動できる範囲に収める
	moveDest.x = std::clamp(moveDest.x, FreeCameraConsts::CameraMoveMinXZ, FreeCameraConsts::CameraMoveMaxXZ);
	moveDest.y = std::clamp(moveDest.y, FreeCameraConsts::CameraMoveMinY, FreeCameraConsts::CameraMoveMaxY);
	moveDest.z = std::clamp(moveDest.z, FreeCameraConsts::CameraMoveMinXZ, FreeCameraConsts::CameraMoveMaxXZ);

	// カメラ回転
	UpdateRotateByMouse();

	// マトリックス設定
	m_mWorld = GetRotationMatrix() * Math::Matrix::CreateTranslation(moveDest);
}

// ============================================================
// 移動
// ============================================================

// ボディの物理確定値・速度から、補間後のワールド変換行列（CenterOfMass基準）を計算する
JPH::RMat44 FreeCamera::CalcInterpolatedTransform(const JPH::Body& body, float remainTime) const
{
	JPH::RVec3 comPos = body.GetCenterOfMassPosition();
	JPH::Quat rot = body.GetRotation();

	// 静的ボディや停止時間（0以下）の場合は補間せず確定値をそのまま返す
	if (remainTime <= 0.0f || body.IsStatic())
	{
		return JPH::RMat44::sRotationTranslation(rot, comPos);
	}

	// 位置の補間
	const JPH::Vec3 linearVel = body.GetLinearVelocity();
	comPos += JPH::RVec3(linearVel * remainTime);

	// 回転の補間（CenterOfMass 基準なので、OffsetCenterOfMassShape のオフセットも自動で考慮される）
	const JPH::Vec3 angularVel = body.GetAngularVelocity();
	const float angSpeed = angularVel.Length();
	if (angSpeed > FreeCameraConsts::AngularEpsilon)
	{
		const JPH::Quat deltaRot = JPH::Quat::sRotation(angularVel / angSpeed, angSpeed * remainTime);
		rot = (deltaRot * rot).Normalized();
	}

	return JPH::RMat44::sRotationTranslation(rot, comPos);
}

void FreeCamera::ResolvePenetration(Math::Vector3& pos) const
{
	JPH::SphereShape sphereShape(FreeCameraConsts::CamHitRadius);
	const auto& bodyLockInterface = PHYSICSMGR.GetSystem().GetBodyLockInterface();	// CollisionDispatch 用

	// エディターのギミック停止中は端数時間を 0 にして補間しない
	const float remainTime = (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) ? 0.0f : SCENEMGR.GetPlayAccumulateTime();

	JPH::CollideShapeSettings collideSettings;
	collideSettings.mMaxSeparationDistance = 0.0f;	// 接触までは許容し、実際のめり込みのみ検出

	// 登録済みボディを直接走査し、補間後トランスフォームで判定する
	for (const JPH::BodyID& bodyID : m_hitBodyIDs)
	{
		JPH::BodyLockRead lock(bodyLockInterface, bodyID);
		if (!lock.Succeeded()) continue;

		const JPH::Body& body = lock.GetBody();
		if (!body.IsInBroadPhase()) continue;

		const JPH::RMat44 targetComTransform = CalcInterpolatedTransform(body, remainTime);
		const JPH::RMat44 currentTrans = JPH::RMat44::sTranslation(JPH::RVec3(pos.x, pos.y, pos.z));

		JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collideCollector;
		JPH::CollisionDispatch::sCollideShapeVsShape(
			&sphereShape,
			body.GetShape(),
			JPH::Vec3::sReplicate(1.0f),
			JPH::Vec3::sReplicate(1.0f),
			currentTrans,
			targetComTransform,
			JPH::SubShapeIDCreator(),
			JPH::SubShapeIDCreator(),
			collideSettings,
			collideCollector
		);

		for (const JPH::CollideShapeResult& hit : collideCollector.mHits)
		{
			// 1mm以上めり込んでいる場合のみ、ちょうど表面（0mm）まで押し戻す（余分なマージンを足さない）
			if (hit.mPenetrationDepth > FreeCameraConsts::MinPenetrationDepth)
			{
				const JPH::Vec3 pushDir = -hit.mPenetrationAxis.Normalized();
				pos += Math::Vector3(pushDir.GetX(), pushDir.GetY(), pushDir.GetZ()) * hit.mPenetrationDepth;
			}
		}
	}
}

void FreeCamera::SlideMove(Math::Vector3& pos, const Math::Vector3& move) const
{
	JPH::SphereShape sphereShape(FreeCameraConsts::CamHitRadius);
	const auto& bodyLockInterface = PHYSICSMGR.GetSystem().GetBodyLockInterface();	// CollisionDispatch 用

	// エディターのギミック停止中は端数時間を 0 にして補間しない
	const float remainTime = (STAGEMGR.IsEditMode() && STAGEMGR.GetIsGimmickStop()) ? 0.0f : SCENEMGR.GetPlayAccumulateTime();

	// 反復スライド（2面同時接触時の外積スライド＋デッドゾーン付き）
	Math::Vector3 remainingMove = move;

	JPH::ShapeCastSettings castSettings;
	castSettings.mBackFaceModeTriangles = JPH::EBackFaceMode::IgnoreBackFaces;
	castSettings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideOnlyWithActive;

	// 衝突した面の法線を記録しておく（角でのピンポン防止用）
	std::vector<Math::Vector3> hitNormals;

	for (int iteration = 0; iteration < FreeCameraConsts::MaxSlideIteration; ++iteration)
	{
		// 移動量がほぼ0になったら計算を打ち切る（微小振動の防止）
		const float moveLength = remainingMove.Length();
		if (moveLength < FreeCameraConsts::MinSlideLength) break;

		const JPH::RMat44 startTrans = JPH::RMat44::sTranslation(JPH::RVec3(pos.x, pos.y, pos.z));
		const JPH::Vec3 castDir(remainingMove.x, remainingMove.y, remainingMove.z);

		JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> collector;

		// 登録済みボディを直接走査し、補間後トランスフォームのローカル空間でキャストする
		for (const JPH::BodyID& bodyID : m_hitBodyIDs)
		{
			JPH::BodyLockRead lock(bodyLockInterface, bodyID);
			if (!lock.Succeeded()) continue;

			const JPH::Body& body = lock.GetBody();
			if (!body.IsInBroadPhase()) continue;

			const JPH::RMat44 targetComTransform = CalcInterpolatedTransform(body, remainTime);
			const JPH::RMat44 invTargetComTransform = targetComTransform.InversedRotationTranslation();

			// カメラ球のキャストを、補間後ボディのローカル空間へ変換
			const JPH::Mat44 localStartTrans = (invTargetComTransform * startTrans).ToMat44();
			const JPH::Vec3 localCastDir = invTargetComTransform.Multiply3x3(castDir);
			const JPH::ShapeCast localShapeCast(&sphereShape, JPH::Vec3::sReplicate(1.0f), localStartTrans, localCastDir);

			JPH::CollisionDispatch::sCastShapeVsShapeLocalSpace(
				localShapeCast,
				castSettings,
				body.GetShape(),
				JPH::Vec3::sReplicate(1.0f),
				JPH::ShapeFilter(),
				targetComTransform,
				JPH::SubShapeIDCreator(),
				JPH::SubShapeIDCreator(),
				collector
			);
		}

		// 何にも当たらなければ、残りの移動量をそのまま進めて終了
		if (!collector.HadHit())
		{
			pos += remainingMove;
			break;
		}

		const JPH::ShapeCastResult& hit = collector.mHit;

		// 壁の手前まで進める
		const float hitDistance = moveLength * hit.mFraction;
		const float safeDistance = std::max(0.0f, hitDistance - FreeCameraConsts::SkinWidth);

		const Math::Vector3 moveDir = remainingMove / moveLength;
		pos += moveDir * safeDistance;
		remainingMove -= moveDir * safeDistance;

		// 当たった面の法線
		const JPH::Vec3 jphNormal = -hit.mPenetrationAxis.Normalized();
		const Math::Vector3 normal(jphNormal.GetX(), jphNormal.GetY(), jphNormal.GetZ());

		// 2つ以上の異なる面にぶつかった場合（床＋壁、または壁＋壁の角）
		bool isCorner = false;
		for (const Math::Vector3& prevNormal : hitNormals)
		{
			// 前の面と今回の面が別の角度なら「角（2面挟み）」と判定
			if (prevNormal.Dot(normal) >= FreeCameraConsts::SameSurfaceDot) continue;

			// 2つの面の交線方向（外積）を計算し、その方向への成分だけを残す
			Math::Vector3 creaseDir = prevNormal.Cross(normal);
			if (creaseDir.LengthSquared() > FreeCameraConsts::MinCreaseLengthSq)
			{
				creaseDir.Normalize();
				remainingMove = creaseDir * remainingMove.Dot(creaseDir);
				isCorner = true;
				break;
			}
		}

		// 1面だけの衝突なら通常の壁ずり計算
		if (!isCorner)
		{
			const float dot = remainingMove.Dot(normal);
			if (dot < 0.0f)
			{
				remainingMove -= normal * dot;
			}
		}

		hitNormals.push_back(normal);
	}
}