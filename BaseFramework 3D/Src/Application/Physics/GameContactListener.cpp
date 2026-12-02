#include "GameContactListener.h"
#include "PhysicsLayer.h"
#include "../Const/PhysicsMaterialConsts.h"

//オブジェクトのインクルード
#include "../GameObject/BowlingPin/PinBase/PinBase.h"
#include "../GameObject/BowlingBall/BowlingBall.h"

void GameContactListener::OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;
	// 衝突位置の確認
	// 1. マニフォールドの基準となるワールド座標（Base Offset）
	JPH::RVec3 baseOffset = inManifold.mBaseOffset;
	// 2. 最初の接触点のローカル相対座標（Body1 側）
	JPH::Vec3 relativePoint = inManifold.mRelativeContactPointsOn1[0];
	// 3. ワールド空間での実際の衝突位置を算出
	JPH::RVec3 worldContactPoint = baseOffset + relativePoint;

	// 1. 衝突した2つのレイヤーを取得
	JPH::ObjectLayer layer1 = inBody1.GetObjectLayer();
	JPH::ObjectLayer layer2 = inBody2.GetObjectLayer();

	// ボディーと SubShapeID を取得
	const JPH::Body* body1 = &inBody1;
	const JPH::Body* body2 = &inBody2;
	JPH::SubShapeID subShapeID1 = inManifold.mSubShapeID1;
	JPH::SubShapeID subShapeID2 = inManifold.mSubShapeID2;

	// 衝突法線（初期値は Body1 -> Body2）
	JPH::Vec3 normal = inManifold.mWorldSpaceNormal;

	// 番号が小さいレイヤーを基準にする
	if (layer1 > layer2)
	{
		std::swap(layer1, layer2);
		std::swap(body1, body2);
		std::swap(subShapeID1, subShapeID2); // ★ SubShapeID も入れ替えと連動させる

		// 法線反転
		normal = -normal;
	}

	// 固定された body1 / body2 から事前キャスト
	auto* gameObj1 = reinterpret_cast<KdGameObject*>(body1->GetUserData());
	auto* gameObj2 = reinterpret_cast<KdGameObject*>(body2->GetUserData());

	// Terrain & Player
	if (layer1 == Layers::TERRAIN && layer2 == Layers::BOWLINGBALL)
	{
		// 地形（body1）と確定したため、swap対応済みの subShapeID1 から安全にマテリアルを取得
		const JPH::PhysicsMaterial* hitMaterial = GetMaterialRecursively(body1->GetShape(), subShapeID1);

		if (hitMaterial)
		{
			// カスタムマテリアルにキャストして物理係数（反発・摩擦）を上書き設定
			if (auto* terrainMat = dynamic_cast<const TerrainPhysicsMaterial*>(hitMaterial))
			{
				ioSettings.mCombinedRestitution = terrainMat->GetRestitution();
				ioSettings.mCombinedFriction = terrainMat->GetFriction();

				// UserData から プレイヤーオブジェクトのポインタを復元
				if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
				{
					// 回転減速を通知
					ball->UpdateRollingResistance(terrainMat->GetRollingResistance());
				}
			}

			// 当たったことを通知
			// UserData から プレイヤーオブジェクトのポインタを復元
			if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
			{
				ball->OnContactAdded(layer1, hitMaterial->GetDebugName(), body2->GetLinearVelocity(), worldContactPoint, normal);
			}
		}
	}

	// Finish-SpeedUP & Player
	if ((layer1 == Layers::FINISHAREA || layer1 == Layers::SPEEDUPAREA) && layer2 == Layers::BOWLINGBALL)
	{
		// 当たったことを通知
		// UserData から プレイヤーオブジェクトのポインタを復元
		if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
		{
			ball->OnContactAdded(layer1, "None", body2->GetLinearVelocity(), worldContactPoint, normal);
		}
	}

	// Player & Pin
	if (layer1 == Layers::BOWLINGBALL && layer2 == Layers::BOWLINGPIN)
	{
		// UserData から ピンオブジェクトのポインタを復元
		if (auto* pin = dynamic_cast<PinBase*>(gameObj2))
		{
			// プレイヤーの現在速度を取得してピンに通知！
			JPH::Vec3 playerVel = body1->GetLinearVelocity();
			pin->OnHit(playerVel);
		}

		// UserData から プレイヤーオブジェクトのポインタを復元
		if (auto* ball = dynamic_cast<BowlingBall*>(gameObj1))
		{
			// ピンに当たったことを通知
			ball->OnHitPin();
		}
	}

	// Pin & Pin
	if (layer1 == Layers::BOWLINGPIN && layer2 == Layers::BOWLINGPIN)
	{
		// UserData から ピンオブジェクトのポインタを復元
		auto* pin1 = dynamic_cast<PinBase*>(gameObj1);
		auto* pin2 = dynamic_cast<PinBase*>(gameObj2);

		// どちらもあることを確認
		if (pin1 && pin2)
		{
			const JPH::Vec3 vel1 = body1->GetLinearVelocity();
			const JPH::Vec3 vel2 = body2->GetLinearVelocity();
			const JPH::Vec3 relVel = vel1 - vel2;

			// 一定以上の相対速度で衝突した場合のみ連鎖ヒットさせる
			constexpr float MinPinChainSpeedSq = 0.5f;
			if (relVel.LengthSq() > MinPinChainSpeedSq)
			{
				// 速く動いている側の速度を基準に、双方に通知（既に m_isHit == true の方は自動で return される）
				if (vel1.LengthSq() > vel2.LengthSq())
				{
					pin2->OnHit(vel1);
				}
				else
				{
					pin1->OnHit(vel2);
				}
			}
		}
	}
}

void GameContactListener::OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;
	// 衝突位置の確認
	// 1. マニフォールドの基準となるワールド座標（Base Offset）
	JPH::RVec3 baseOffset = inManifold.mBaseOffset;
	// 2. 最初の接触点のローカル相対座標（Body1 側）
	JPH::Vec3 relativePoint = inManifold.mRelativeContactPointsOn1[0];
	// 3. ワールド空間での実際の衝突位置を算出
	JPH::RVec3 worldContactPoint = baseOffset + relativePoint;

	// 1. 衝突した2つのレイヤーを取得
	JPH::ObjectLayer layer1 = inBody1.GetObjectLayer();
	JPH::ObjectLayer layer2 = inBody2.GetObjectLayer();

	// ボディーと SubShapeID を取得
	const JPH::Body* body1 = &inBody1;
	const JPH::Body* body2 = &inBody2;
	JPH::SubShapeID subShapeID1 = inManifold.mSubShapeID1;
	JPH::SubShapeID subShapeID2 = inManifold.mSubShapeID2;

	// 衝突法線（初期値は Body1 -> Body2）
	JPH::Vec3 normal = inManifold.mWorldSpaceNormal;

	// 番号が小さいレイヤーを基準にする
	if (layer1 > layer2)
	{
		std::swap(layer1, layer2);
		std::swap(body1, body2);
		std::swap(subShapeID1, subShapeID2); // ★ SubShapeID も入れ替えと連動させる

		// 法線反転
		normal = -normal;
	}

	// 固定された body1 / body2 から事前キャスト
	auto* gameObj1 = reinterpret_cast<KdGameObject*>(body1->GetUserData());
	auto* gameObj2 = reinterpret_cast<KdGameObject*>(body2->GetUserData());

	// =================================================================
	// Terrain & BowlingBall 判定部分（地形確定後に実行）
	// =================================================================
	if (layer1 == Layers::TERRAIN && layer2 == Layers::BOWLINGBALL)
	{
		// 地形（body1）と確定したため、swap対応済みの subShapeID1 から安全にマテリアルを取得
		const JPH::PhysicsMaterial* hitMaterial = GetMaterialRecursively(body1->GetShape(), subShapeID1);

		if (hitMaterial)
		{
			// カスタムマテリアルにキャストして物理係数（反発・摩擦）を上書き設定
			if (auto* terrainMat = dynamic_cast<const TerrainPhysicsMaterial*>(hitMaterial))
			{
				ioSettings.mCombinedRestitution = terrainMat->GetRestitution();
				ioSettings.mCombinedFriction = terrainMat->GetFriction();

				// UserData から プレイヤーオブジェクトのポインタを復元
				if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
				{
					// 回転減速を通知
					ball->UpdateRollingResistance(terrainMat->GetRollingResistance());
				}
			}

			// 接触を通知する
			// UserData から プレイヤーオブジェクトのポインタを復元
			if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
			{
				ball->OnContactPersisted(layer1, hitMaterial->GetDebugName());
			}
		}
	}

	// Finish-SpeedUP & Player
	if ((layer1 == Layers::FINISHAREA || layer1 == Layers::SPEEDUPAREA) && layer2 == Layers::BOWLINGBALL)
	{
		// 当たったことを通知
		// UserData から プレイヤーオブジェクトのポインタを復元
		if (auto* ball = dynamic_cast<BowlingBall*>(gameObj2))
		{
			ball->OnContactPersisted(layer1, "None");
		}
	}

	//// Player & Pin
	//if (layer1 == Layers::BOWLINGBALL && layer2 == Layers::BOWLINGPIN)
	//{
	//	// UserData から ピンオブジェクトのポインタを復元
	//	if (auto* pin = dynamic_cast<PinBase*>(gameObj2))
	//	{
	//		// プレイヤーの現在速度を取得してピンに通知！
	//		JPH::Vec3 playerVel = body1->GetLinearVelocity();
	//		pin->OnHit(playerVel);
	//	}

	//	// UserData から プレイヤーオブジェクトのポインタを復元
	//	if (auto* ball = dynamic_cast<BowlingBall*>(gameObj1))
	//	{
	//		// ピンに当たったことを通知
	//		ball->OnHitPin();
	//	}
	//}

	//// Pin & Pin
	//if (layer1 == Layers::BOWLINGPIN && layer2 == Layers::BOWLINGPIN)
	//{
	//	// UserData から ピンオブジェクトのポインタを復元
	//	auto* pin = dynamic_cast<PinBase*>(gameObj1);
	//	auto* pin2 = dynamic_cast<PinBase*>(gameObj2);

	//	// どちらもあることを確認
	//	if (pin && pin2)
	//	{
	//		// ピン１が既に当てられているならピン２の吹っ飛びを呼ぶ
	//		if (pin->GetIsHit())
	//		{
	//			// プレイヤーの現在速度を取得してピンに通知！
	//			JPH::Vec3 pinVel = body1->GetLinearVelocity();
	//			pin2->OnHit(pinVel);
	//		}

	//		// ピン２が既に当てられているならピン１の吹っ飛びを呼ぶ
	//		if (pin2->GetIsHit())
	//		{
	//			// プレイヤーの現在速度を取得してピンに通知！
	//			JPH::Vec3 pinVel = body2->GetLinearVelocity();
	//			pin->OnHit(pinVel);
	//		}
	//	}
	//}
}

JPH::ValidateResult GameContactListener::OnContactValidate(const JPH::Body& inBody1, const JPH::Body& inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult& inCollisionResult)
{
	// 1. ワールド空間での衝突位置（Body1側を基準に固定）
	JPH::RVec3 worldContactPoint = inBaseOffset + inCollisionResult.mContactPointOn1;

	// 2. レイヤー・ボディ・SubShapeID を取得
	JPH::ObjectLayer layer1 = inBody1.GetObjectLayer();
	JPH::ObjectLayer layer2 = inBody2.GetObjectLayer();

	const JPH::Body* body1 = &inBody1;
	const JPH::Body* body2 = &inBody2;
	JPH::SubShapeID subShapeID1 = inCollisionResult.mSubShapeID1;
	JPH::SubShapeID subShapeID2 = inCollisionResult.mSubShapeID2;

	// 3. 衝突法線を算出（Body1 -> Body2 の向きに揃える）
	JPH::Vec3 normal = JPH::Vec3::sZero();
	float axisLen = inCollisionResult.mPenetrationAxis.Length();
	if (axisLen > 1e-6f)
	{
		normal = -inCollisionResult.mPenetrationAxis / axisLen;
	}

	// 4. 番号が小さいレイヤーを基準に揃える
	if (layer1 > layer2)
	{
		std::swap(layer1, layer2);
		std::swap(body1, body2);
		std::swap(subShapeID1, subShapeID2);
		normal = -normal;
	}

	// 5. 事前キャスト
	auto gameObj1 = reinterpret_cast<KdGameObject*>(body1->GetUserData());
	auto gameObj2 = reinterpret_cast<KdGameObject*>(body2->GetUserData());

	// 地形・プレイヤー
	if (layer1 == Layers::TERRAIN && layer2 == Layers::BOWLINGBALL)
	{
		
	}

	// 接触を許可
	return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
}
