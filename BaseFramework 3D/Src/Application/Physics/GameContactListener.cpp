#include "GameContactListener.h"
#include "PhysicsLayer.h"

// 定数
#include "../Const/PhysicsMaterialConsts.h"

// コンポーネント
#include "../Component/PhysicsComponent/PhysicsComponent.h"

// ゲームオブジェクト
#include "../GameObject/BowlingBall/BowlingBall.h"
#include "../GameObject/BowlingPin/PinBase/PinBase.h"

namespace
{
	// 接触相手がマテリアルを持たないとき（エリアなど）に、ボールへ渡す名前
	constexpr const char* kNoMaterialName = "None";

	// ピン同士の連鎖ヒットを起こす最小の相対速度の2乗
	constexpr float kMinPinChainSpeedSq = 0.5f;

	// 接触した2つのボディ（番号が小さいレイヤーが1側になるように並べ替えたもの）
	struct ContactPair
	{
		const JPH::Body* body1;
		const JPH::Body* body2;
		JPH::ObjectLayer layer1;
		JPH::ObjectLayer layer2;
		JPH::SubShapeID subShapeID1;
		JPH::SubShapeID subShapeID2;
		JPH::Vec3 normal;		// body1 -> body2 の向き
	};

	// 番号が小さいレイヤーを基準に、ボディ・SubShapeID・法線を並べ替える
	ContactPair MakeContactPair(const JPH::Body& inBody1, const JPH::Body& inBody2,
		JPH::SubShapeID subShapeID1, JPH::SubShapeID subShapeID2, JPH::Vec3 normal)
	{
		ContactPair pair =
		{
			&inBody1, &inBody2,
			inBody1.GetObjectLayer(), inBody2.GetObjectLayer(),
			subShapeID1, subShapeID2,
			normal
		};

		if (pair.layer1 > pair.layer2)
		{
			std::swap(pair.layer1, pair.layer2);
			std::swap(pair.body1, pair.body2);
			std::swap(pair.subShapeID1, pair.subShapeID2);	// SubShapeID も入れ替えと連動させる
			pair.normal = -pair.normal;						// 法線反転
		}

		return pair;
	}

	// ワールド空間での、最初の接触点
	JPH::RVec3 GetWorldContactPoint(const JPH::ContactManifold& manifold)
	{
		// マニフォールドの基準座標 + 最初の接触点のローカル相対座標（Body1 側）
		return manifold.mBaseOffset + manifold.mRelativeContactPointsOn1[0];
	}

	// ボディの UserData から、ゲームオブジェクトを復元する（別の型のとき、UserData が無いときは nullptr）
	template<typename T>
	T* GetGameObject(const JPH::Body* body)
	{
		return dynamic_cast<T*>(reinterpret_cast<KdGameObject*>(body->GetUserData()));
	}

	// SubShapeID からマテリアルを取得する（複合形状は、子の形状を再帰でたどる）
	const JPH::PhysicsMaterial* GetMaterialRecursively(const JPH::Shape* inShape, const JPH::SubShapeID& inSubShapeID)
	{
		if (!inShape || inSubShapeID.IsEmpty()) return nullptr;

		// 1. ScaledShape や RotatedTranslatedShape のアンラップ
		JPH::SubShapeID remainderID;
		const JPH::Shape* leafShape = inShape->GetLeafShape(inSubShapeID, remainderID);
		if (!leafShape) return nullptr;

		// 2. CompoundShape（複合形状）の場合、子 Shape をたどる
		if (leafShape->GetType() == JPH::EShapeType::Compound)
		{
			const auto* compoundShape = static_cast<const JPH::CompoundShape*>(leafShape);

			// SubShapeID から子 Shape のインデックスを取得
			JPH::SubShapeID subRemainder;
			const uint32_t subShapeIndex = compoundShape->GetSubShapeIndexFromID(remainderID, subRemainder);

			if (subShapeIndex < compoundShape->GetNumSubShapes())
			{
				const JPH::Shape* childShape = compoundShape->GetSubShape(subShapeIndex).mShape;
				return GetMaterialRecursively(childShape, subRemainder);
			}
			return nullptr;
		}

		// 3. MeshShape または通常の Shape からマテリアルを取得
		return leafShape->GetMaterial(remainderID);
	}

	// 地形のマテリアルを取得して、物理係数（反発・摩擦）を接触設定に反映し、回転抵抗をボールに通知する。
	// 取得したマテリアルを返す（無ければ nullptr）
	const JPH::PhysicsMaterial* ApplyTerrainMaterial(const JPH::Body& terrain, const JPH::SubShapeID& subShapeID,
		JPH::ContactSettings& ioSettings, BowlingBall* ball)
	{
		const JPH::PhysicsMaterial* hitMaterial = GetMaterialRecursively(terrain.GetShape(), subShapeID);
		if (!hitMaterial) return nullptr;

		// カスタムマテリアルにキャストして、物理係数を上書き設定
		if (const auto* terrainMat = dynamic_cast<const TerrainPhysicsMaterial*>(hitMaterial))
		{
			ioSettings.mCombinedRestitution = terrainMat->GetRestitution();
			ioSettings.mCombinedFriction = terrainMat->GetFriction();

			// 回転減速を通知
			if (ball)
			{
				ball->UpdateRollingResistance(terrainMat->GetRollingResistance());
			}
		}

		return hitMaterial;
	}

	// ボール & ピン：ピンにボールの速度を伝え、ボールにピンに当たったことを通知する（ボールが1側、ピンが2側）
	void NotifyBallHitPin(const ContactPair& pair)
	{
		if (PinBase* pin = GetGameObject<PinBase>(pair.body2))
		{
			// プレイヤーの現在速度を取得してピンに通知
			pin->OnHit(pair.body1->GetLinearVelocity());
		}

		if (BowlingBall* ball = GetGameObject<BowlingBall>(pair.body1))
		{
			ball->OnHitPin();
		}
	}

	// ピン & ピン：一定以上の相対速度で衝突した場合のみ連鎖ヒットさせる
	void NotifyPinChainHit(const ContactPair& pair)
	{
		PinBase* pin1 = GetGameObject<PinBase>(pair.body1);
		PinBase* pin2 = GetGameObject<PinBase>(pair.body2);

		// どちらもあることを確認
		if (!pin1 || !pin2) return;

		const JPH::Vec3 vel1 = pair.body1->GetLinearVelocity();
		const JPH::Vec3 vel2 = pair.body2->GetLinearVelocity();
		if ((vel1 - vel2).LengthSq() <= kMinPinChainSpeedSq) return;

		// 速く動いている側の速度を基準に、もう一方に通知（既に当たっている方は、OnHit 側で無視される）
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

// ============================================================
// 接触した瞬間
// ============================================================

void GameContactListener::OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;

	const JPH::RVec3 worldContactPoint = GetWorldContactPoint(inManifold);
	const ContactPair pair = MakeContactPair(inBody1, inBody2, inManifold.mSubShapeID1, inManifold.mSubShapeID2, inManifold.mWorldSpaceNormal);

	if (pair.layer1 == Layers::TERRAIN && pair.layer2 == Layers::BOWLINGBALL)
	{
		// 地形 & ボール
		BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2);
		const JPH::PhysicsMaterial* hitMaterial = ApplyTerrainMaterial(*pair.body1, pair.subShapeID1, ioSettings, ball);

		// 当たったことを通知
		if (hitMaterial && ball)
		{
			ball->OnContactAdded(pair.layer1, hitMaterial->GetDebugName(), pair.body2->GetLinearVelocity(), worldContactPoint, pair.normal);
		}
	}
	else if ((pair.layer1 == Layers::FINISHAREA || pair.layer1 == Layers::SPEEDUPAREA) && pair.layer2 == Layers::BOWLINGBALL)
	{
		// ゴール・加速エリア & ボール：当たったことを通知
		if (BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2))
		{
			ball->OnContactAdded(pair.layer1, kNoMaterialName, pair.body2->GetLinearVelocity(), worldContactPoint, pair.normal);
		}
	}
	else if (pair.layer1 == Layers::BOWLINGBALL && pair.layer2 == Layers::BOWLINGPIN)
	{
		// ボール & ピン
		NotifyBallHitPin(pair);
	}
	else if (pair.layer1 == Layers::BOWLINGPIN && pair.layer2 == Layers::BOWLINGPIN)
	{
		// ピン & ピン
		NotifyPinChainHit(pair);
	}
}

// ============================================================
// 接触し続けている間
// ============================================================

void GameContactListener::OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;

	const ContactPair pair = MakeContactPair(inBody1, inBody2, inManifold.mSubShapeID1, inManifold.mSubShapeID2, inManifold.mWorldSpaceNormal);

	if (pair.layer1 == Layers::TERRAIN && pair.layer2 == Layers::BOWLINGBALL)
	{
		// 地形 & ボール
		BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2);
		const JPH::PhysicsMaterial* hitMaterial = ApplyTerrainMaterial(*pair.body1, pair.subShapeID1, ioSettings, ball);

		// 接触を通知する
		if (hitMaterial && ball)
		{
			ball->OnContactPersisted(pair.layer1, hitMaterial->GetDebugName());
		}
	}
	else if ((pair.layer1 == Layers::FINISHAREA || pair.layer1 == Layers::SPEEDUPAREA) && pair.layer2 == Layers::BOWLINGBALL)
	{
		// ゴール・加速エリア & ボール：接触を通知する
		if (BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2))
		{
			ball->OnContactPersisted(pair.layer1, kNoMaterialName);
		}
	}
}

// ============================================================
// 接触の検証
// ============================================================

JPH::ValidateResult GameContactListener::OnContactValidate(const JPH::Body& /*inBody1*/, const JPH::Body& /*inBody2*/, JPH::RVec3Arg /*inBaseOffset*/, const JPH::CollideShapeResult& /*inCollisionResult*/)
{
	// 現在は特別な除外をせず、全ての接触を許可する。
	// そもそも当たっていないことにしたい組み合わせが出てきたら、ここで判定する
	return JPH::ValidateResult::AcceptAllContactsForThisBodyPair;
}