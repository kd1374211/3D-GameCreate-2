#include "FreeCamera.h"
#include "../../../Physics/PhysicsManager.h"
#include "../../../StageManager/StageManager.h"
#include "../../Terrain/TerrainBase.h"
#include "../../../Const/DeviceAndKey.h"
#include "../../../Cursor/CursorManager.h"
#include "../../../Scene/SceneManager.h"

void FreeCamera::Init()
{
	// 親クラスの初期化呼び出し
	CameraBase::Init();
}

void FreeCamera::Update()
{
	// アクティブじゃないならスキップ
	if (!m_isDefault)return;

	// ゲームDt取得
	float gameDt = SCENEMGR.GetDeltaGameTime();

	// WASDでカメラ移動
	Math::Vector3 moveDir = Math::Vector3::Zero;
	if (KdInputManager::Instance().IsPress(GetKeyRegistName('W')) || KdInputManager::Instance().IsHold(GetKeyRegistName('W')))
	{
		moveDir.z += 1.0f;
	}
	if (KdInputManager::Instance().IsPress(GetKeyRegistName('S')) || KdInputManager::Instance().IsHold(GetKeyRegistName('S')))
	{
		moveDir.z -= 1.0f;
	}
	if (KdInputManager::Instance().IsPress(GetKeyRegistName('A')) || KdInputManager::Instance().IsHold(GetKeyRegistName('A')))
	{
		moveDir.x -= 1.0f;
	}
	if (KdInputManager::Instance().IsPress(GetKeyRegistName('D')) || KdInputManager::Instance().IsHold(GetKeyRegistName('D')))
	{
		moveDir.x += 1.0f;
	}
	moveDir.Normalize();

	// SPACEとCONTROLで上下移動
	float moveDirY = 0.0f;
	bool isMoveYActive = false;
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_SPACE)) || KdInputManager::Instance().IsHold(GetKeyRegistName(VK_SPACE)))
	{
		moveDirY += 1.0f;
		isMoveYActive = !isMoveYActive;
	}
	if (KdInputManager::Instance().IsPress(GetKeyRegistName(VK_CONTROL)) || KdInputManager::Instance().IsHold(GetKeyRegistName(VK_CONTROL)))
	{
		moveDirY -= 1.0f;
		isMoveYActive = !isMoveYActive;
	}

	// 現在の視点に合わせて移動方向を歪める
	moveDir = Math::Vector3::TransformNormal(moveDir, GetRotationMatrix());
	// Yだけ個別に用意する
	if (isMoveYActive)
	{
		moveDir.y = moveDirY;
	}

	// 移動量を計算
	m_move = moveDir * FreeCameraConsts::CameraMoveSpeed * gameDt;
}

void FreeCamera::PostUpdate()
{
	if (!m_isDefault) return;

	Math::Vector3 currentPos = GetPos();
	Math::Vector3 moveDest = currentPos;

	// 入力による移動量がほぼゼロなら、位置移動と衝突判定をスキップ（静止時の振動防止）
	if (m_move.LengthSquared() > 1e-8f)
	{
		JPH::SphereShape sphereShape(FreeCameraConsts::CamHitRadius);
		const auto& narrowPhase = PHYSICSMGR.GetSystem().GetNarrowPhaseQuery();

		// ---------------------------------------------------------
		// 1. 緊急用のめり込み解消（深くめり込んだ場合のみ最小限戻す）
		// ---------------------------------------------------------
		{
			JPH::CollideShapeSettings collideSettings;
			collideSettings.mMaxSeparationDistance = 0.0f; // 接触までは許容し、実際のめり込みのみ検出

			JPH::AllHitCollisionCollector<JPH::CollideShapeCollector> collideCollector;
			JPH::RMat44 currentTrans = JPH::RMat44::sTranslation(JPH::RVec3(moveDest.x, moveDest.y, moveDest.z));

			narrowPhase.CollideShape(
				&sphereShape, JPH::Vec3::sReplicate(1.0f), currentTrans,
				collideSettings, JPH::RVec3::sZero(), collideCollector, {}, {}, *m_hitObjList
			);

			for (const JPH::CollideShapeResult& hit : collideCollector.mHits)
			{
				// 1mm以上めり込んでいる場合のみ、ちょうど表面（0mm）まで押し戻す（余分なマージンを足さない）
				if (hit.mPenetrationDepth > 0.001f)
				{
					JPH::Vec3 pushDir = -hit.mPenetrationAxis.Normalized();
					moveDest += Math::Vector3(pushDir.GetX(), pushDir.GetY(), pushDir.GetZ()) * hit.mPenetrationDepth;
				}
			}
		}

		// ---------------------------------------------------------
		// 2. 反復スライド（2面同時接触時の外積スライド＋デッドゾーン付き）
		// ---------------------------------------------------------
		Math::Vector3 remainingMove = m_move;
		const float skinWidth = 0.005f; // 壁から5mm手前で止める

		JPH::ShapeCastSettings castSettings;
		castSettings.mBackFaceModeTriangles = JPH::EBackFaceMode::IgnoreBackFaces;
		castSettings.mActiveEdgeMode = JPH::EActiveEdgeMode::CollideOnlyWithActive;

		// 衝突した面の法線を記録しておく（角でのピンポン防止用）
		std::vector<Math::Vector3> hitNormals;

		for (int iteration = 0; iteration < 3; ++iteration)
		{
			float moveLength = remainingMove.Length();
			// 【重要】デッドゾーン：移動量が0.1mm未満になったら計算を打ち切る（微小振動の防止）
			if (moveLength < 0.0001f) break;

			JPH::RMat44 startTrans = JPH::RMat44::sTranslation(JPH::RVec3(moveDest.x, moveDest.y, moveDest.z));
			JPH::Vec3 castDir(remainingMove.x, remainingMove.y, remainingMove.z);
			JPH::RShapeCast shapeCast(&sphereShape, JPH::Vec3::sReplicate(1.0f), startTrans, castDir);

			JPH::ClosestHitCollisionCollector<JPH::CastShapeCollector> collector;
			narrowPhase.CastShape(
				shapeCast, castSettings, JPH::RVec3::sZero(), collector, {}, {}, *m_hitObjList
			);

			if (collector.HadHit())
			{
				const JPH::ShapeCastResult& hit = collector.mHit;

				float hitDistance = moveLength * hit.mFraction;
				float safeDistance = std::max(0.0f, hitDistance - skinWidth);

				Math::Vector3 moveDir = remainingMove / moveLength;
				moveDest += moveDir * safeDistance;
				remainingMove -= moveDir * safeDistance;

				JPH::Vec3 jphNormal = -hit.mPenetrationAxis.Normalized();
				Math::Vector3 normal(jphNormal.GetX(), jphNormal.GetY(), jphNormal.GetZ());

				// 2つ以上の異なる面にぶつかった場合（床＋壁、または壁＋壁の角）
				bool isCorner = false;
				for (const auto& prevNormal : hitNormals)
				{
					// 前の面と今回の面が別の角度（内積が0.99未満）なら「角（2面挟み）」と判定
					if (prevNormal.Dot(normal) < 0.99f)
					{
						// 2つの面の交線方向（外積）を計算し、その方向への成分だけを残す
						Math::Vector3 creaseDir = prevNormal.Cross(normal);
						if (creaseDir.LengthSquared() > 1e-6f)
						{
							creaseDir.Normalize();
							remainingMove = creaseDir * remainingMove.Dot(creaseDir);
							isCorner = true;
							break;
						}
					}
				}

				// 1面だけの衝突なら通常の壁ずり計算
				if (!isCorner)
				{
					float dot = remainingMove.Dot(normal);
					if (dot < 0.0f)
					{
						remainingMove -= normal * dot;
					}
				}

				hitNormals.push_back(normal);
			}
			else
			{
				moveDest += remainingMove;
				break;
			}
		}
	}

	// クランプ
	moveDest.x = std::clamp(moveDest.x, FreeCameraConsts::CameraMoveMinXZ, FreeCameraConsts::CameraMoveMaxXZ);
	moveDest.y = std::clamp(moveDest.y, FreeCameraConsts::CameraMoveMinY, FreeCameraConsts::CameraMoveMaxY);
	moveDest.z = std::clamp(moveDest.z, FreeCameraConsts::CameraMoveMinXZ, FreeCameraConsts::CameraMoveMaxXZ);
	SetPos(moveDest);

	// カメラ回転
	UpdateRotateByMouse();

	// マトリックス設定
	Math::Matrix trans = Math::Matrix::CreateTranslation(GetPos());
	Math::Matrix rotat = GetRotationMatrix();
	m_mWorld = rotat * trans;
}
