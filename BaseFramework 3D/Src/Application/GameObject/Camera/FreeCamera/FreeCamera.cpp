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
	// アクティブじゃないならスキップ
	if (!m_isDefault)return;

	// 移動先
	Math::Vector3 moveDest = Math::Vector3::Zero;

	// 移動先に向けてレイを飛ばす
	Math::Vector3 currentPos = GetPos();
	Math::Vector3 moveDir = m_move;
	moveDir.Normalize();
	Math::Vector3 rayTarget = currentPos + m_move + moveDir * FreeCameraConsts::CamHitRadius;
	Math::Vector3 rayDirection = rayTarget - currentPos;

	// レイを作成
	JPH::RRayCast rayCast;
	rayCast.mOrigin = JPH::RVec3(currentPos.x, currentPos.y, currentPos.z);
	rayCast.mDirection = JPH::RVec3(rayDirection.x, rayDirection.y, rayDirection.z);

	// レイを飛ばす(登録したボディーフィルタを使用)
	bool hasHit = false;
	JPH::RayCastResult hit;
	hasHit = PHYSICSMGR.GetSystem().GetNarrowPhaseQuery().CastRay(rayCast, hit, {}, {}, *m_hitObjList);

	// 当たったら当たった位置に設定
	if (hasHit)
	{
		// 衝突点の3D座標を取得
		JPH::RVec3 hitPos = rayCast.GetPointOnRay(hit.mFraction);
		Math::Vector3 hitVec3Pos = Math::Vector3(hitPos.GetX(), hitPos.GetY(), hitPos.GetZ());

		// 少し位置を補正
		hitVec3Pos -= moveDir * FreeCameraConsts::CamHitRadius;

		moveDest = hitVec3Pos;
	}
	// 当たらなければ移動
	else
	{
		moveDest = currentPos + m_move;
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
