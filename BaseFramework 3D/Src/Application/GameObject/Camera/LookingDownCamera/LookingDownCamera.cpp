#include "LookingDownCamera.h"

// 定数
#include "../../../Const/DeviceAndKey.h"

// 物理・ステージ・カーソル・シーン
#include "../../../Physics/PhysicsManager.h"
#include "../../../StageManager/StageManager.h"
#include "../../../Cursor/CursorManager.h"
#include "../../../Scene/SceneManager.h"

// 地形
#include "../../Terrain/TerrainBase.h"

// ============================================================
// 基本サイクル
// ============================================================

void LookingDownCamera::Update()
{
	// 隠したオブジェクトを元に戻す
	ResetHiddenObjects();

	// アクティブじゃないならスキップ
	if (!m_isDefault) return;

	// ゲームDt取得
	const float gameDt = SCENEMGR.GetDeltaGameTime();

	if (IsKeyDown(VK_LBUTTON))
	{
		// 左クリックを押しながら移動でカメラ移動
		MoveByCursor(gameDt);
	}
	else if (KdInputManager::Instance().IsRelease(GetKeyRegistName(VK_LBUTTON)))
	{
		// 左クリックを離したら蓄積リセット
		ResetStoredCursorMove();
	}
}

void LookingDownCamera::PostUpdate()
{
	// アクティブじゃないならスキップ
	if (!m_isDefault) return;

	// Y座標の設定
	m_viewPos.y = m_lookingDownPosY;

	// マトリックス設定
	const Math::Matrix trans = Math::Matrix::CreateTranslation(m_viewPos);
	const Math::Matrix rotat = Math::Matrix::CreateRotationX(DirectX::XMConvertToRadians(LookingDownCameraConsts::LookDownAngleDeg));
	m_mWorld = rotat * trans;

	// 邪魔なオブジェクトを隠す
	CheckHidingObject();
}

// ============================================================
// 設定
// ============================================================

void LookingDownCamera::CalcViewPointYFromMainTerrain()
{
	// メイン地形からBodyID取得
	const auto spMainTerrain = STAGEMGR.GetTerrain().lock();
	if (!spMainTerrain) return;

	const JPH::BodyID& bodyID = spMainTerrain->GetBodyID();

	// BodyIDから最高点を取得
	const auto& bodyInterface = PHYSICSMGR.GetBodyInterface();
	const JPH::AABox worldBounds = bodyInterface.GetTransformedShape(bodyID).GetWorldSpaceBounds();
	const float maxY = worldBounds.mMax.GetY();

	// 最高点から一定値高い位置に設定
	m_lookingDownPosY = maxY + LookingDownCameraConsts::LookingDownPosY;
}

// ============================================================
// 移動
// ============================================================

void LookingDownCamera::MoveByCursor(float gameDt)
{
	// マウス固定でないならリターン
	if (!CURSOR.GetIsMouseLocked()) return;

	// マウス位置（移動距離）を取得して加算
	const POINT mouseMove = CURSOR.GetFixedCursorPos();
	m_storedTotalCursorMove += Math::Vector2(static_cast<float>(mouseMove.x), static_cast<float>(mouseMove.y));

	// 最大、最小チェック
	m_storedTotalCursorMove.x = std::clamp(m_storedTotalCursorMove.x, -LookingDownCameraConsts::CursorSpeedLimit, LookingDownCameraConsts::CursorSpeedLimit);
	m_storedTotalCursorMove.y = std::clamp(m_storedTotalCursorMove.y, -LookingDownCameraConsts::CursorSpeedLimit, LookingDownCameraConsts::CursorSpeedLimit);

	// 移動距離に補正を掛けてカメラ位置を移動
	m_viewPos.x += m_storedTotalCursorMove.x * LookingDownCameraConsts::CameraMoveSpeed * gameDt;
	m_viewPos.z += m_storedTotalCursorMove.y * LookingDownCameraConsts::CameraMoveSpeed * gameDt;

	// 最大値、最小値に合わせる
	m_viewPos.x = std::clamp(m_viewPos.x, -LookingDownCameraConsts::CameraMovePosLimit, LookingDownCameraConsts::CameraMovePosLimit);
	m_viewPos.z = std::clamp(m_viewPos.z, -LookingDownCameraConsts::CameraMovePosLimit, LookingDownCameraConsts::CameraMovePosLimit);
}

// ============================================================
// 邪魔なオブジェクトの非表示
// ============================================================

void LookingDownCamera::CheckHidingObject()
{
	// 判定したい AABB 箱を定義（カメラの位置から XZ 半径、下方向は長め）
	const JPH::Vec3 viewPos(m_viewPos.x, m_viewPos.y, m_viewPos.z);
	const JPH::AABox box(
		viewPos - JPH::Vec3(LookingDownCameraConsts::HidingAreaHalf, LookingDownCameraConsts::HidingAreaY, LookingDownCameraConsts::HidingAreaHalf),
		viewPos + JPH::Vec3(LookingDownCameraConsts::HidingAreaHalf, 0.0f, LookingDownCameraConsts::HidingAreaHalf));

	// 地形だけを対象に、範囲内のボディを集める
	const GroundObjectFilter grounds;
	JPH::AllHitCollisionCollector<JPH::CollideShapeBodyCollector> collector;
	PHYSICSMGR.GetSystem().GetBroadPhaseQuery().CollideAABox(box, collector, {}, grounds);

	for (const JPH::BodyID& hitBodyID : collector.mHits)
	{
		// カメラの登録リストに入っているものは除外する
		if (m_hitObjList->ShouldCollide(hitBodyID)) continue;

		// hitBodyIDから元のオブジェクトを取得
		const uint64_t userData = PHYSICSMGR.GetBodyInterface().GetUserData(hitBodyID);
		if (userData == 0) continue;

		// TerrainBaseなら描画を止めて、隠したオブジェクトリストに追加
		auto* obj = reinterpret_cast<KdGameObject*>(userData);
		if (auto* terrain = dynamic_cast<TerrainBase*>(obj))
		{
			terrain->SetIsDraw(false);
			m_hiddenObjectList.push_back(userData);
		}
	}
}

void LookingDownCamera::ResetHiddenObjects()
{
	// 隠したオブジェクトの描画を戻す
	for (const uint64_t userData : m_hiddenObjectList)
	{
		// 一応有効確認
		if (userData == 0) continue;

		auto* obj = reinterpret_cast<KdGameObject*>(userData);
		if (auto* terrain = dynamic_cast<TerrainBase*>(obj))
		{
			terrain->SetIsDraw(true);
		}
	}

	m_hiddenObjectList.clear();
}