#include "GameContactListener.h"
#include "PhysicsLayer.h"

// 定数
#include "../Const/PhysicsMaterialConsts.h"

// コンポーネント
#include "../Component/PhysicsComponent/PhysicsComponent.h"

// ゲームオブジェクト
#include "../GameObject/BowlingBall/BowlingBall.h"
#include "../GameObject/BowlingPin/PinBase/PinBase.h"

#include "../Const/ThrowDebugLog.h"

namespace
{
	// 接触相手がマテリアルを持たないとき（エリアなど）に、ボールへ渡す名前
	constexpr const char* kNoMaterialName = "None";

	// ピン同士の連鎖ヒットを起こす最小の相対速度の2乗
	constexpr float kMinPinChainSpeedSq = 0.5f;

	// 地形とボールの衝突で「離れる向き・かすり」として弾く内積の閾値（cosθ）
	// 0.0f で真横〜離れる向きを除外（段差エッジを少し強めに弾きたい場合は -0.1f などに調整）
	constexpr float kIgnoreTerrainNormalDot = 0.0f;

	//速度の正規化を行う最小速度の2乗
	constexpr float kMinBallSpeedSqForNormalCheck = 1e-6f;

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

	// イベントの共通部分（並べ替えキー・レイヤー・速度・位置・法線）を作る
	GameContactEvent MakeEvent(GameContactEvent::Type type, const ContactPair& pair, const JPH::RVec3& worldContactPoint)
	{
		GameContactEvent contactEvent;
		contactEvent.type = type;
		contactEvent.bodyID1 = pair.body1->GetID().GetIndexAndSequenceNumber();
		contactEvent.bodyID2 = pair.body2->GetID().GetIndexAndSequenceNumber();
		contactEvent.subShapeID1 = pair.subShapeID1.GetValue();
		contactEvent.subShapeID2 = pair.subShapeID2.GetValue();
		contactEvent.layer = pair.layer1;
		contactEvent.velocity1 = pair.body1->GetLinearVelocity();
		contactEvent.velocity2 = pair.body2->GetLinearVelocity();
		contactEvent.position = worldContactPoint;
		contactEvent.normal = pair.normal;
		return contactEvent;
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

	// 地形のマテリアル情報
	struct TerrainMaterialInfo
	{
		const JPH::PhysicsMaterial* material = nullptr;		// 無ければ nullptr
		bool hasRollingResistance = false;					// 地形のカスタムマテリアルか
		float rollingResistance = 0.0f;
	};

	// 地形のマテリアルを取得して、物理係数（反発・摩擦）を接触設定に反映する
	TerrainMaterialInfo ApplyTerrainMaterial(const JPH::Body& terrain, const JPH::SubShapeID& subShapeID, JPH::ContactSettings& ioSettings)
	{
		TerrainMaterialInfo info;
		info.material = GetMaterialRecursively(terrain.GetShape(), subShapeID);
		if (!info.material) return info;

		// カスタムマテリアルにキャストして、物理係数を上書き設定
		if (const auto* terrainMat = dynamic_cast<const TerrainPhysicsMaterial*>(info.material))
		{
			ioSettings.mCombinedRestitution = terrainMat->GetRestitution();
			ioSettings.mCombinedFriction = terrainMat->GetFriction();

			info.hasRollingResistance = true;
			info.rollingResistance = terrainMat->GetRollingResistance();
		}

		return info;
	}

	// 1つのイベントを、ゲームオブジェクトに通知する（メインスレッドで呼ぶ）
	void DispatchEvent(const GameContactEvent& e)
	{
		using Type = GameContactEvent::Type;

		switch (e.type)
		{
		case Type::TerrainBallAdded:
			// 回転減速を通知してから、当たったことを通知
			if (e.hasRollingResistance) e.ball->UpdateRollingResistance(e.rollingResistance);
			e.ball->OnContactAdded(e.layer, e.materialName, e.velocity2, e.position, e.normal);
			break;

		case Type::TerrainBallPersisted:
			if (e.hasRollingResistance) e.ball->UpdateRollingResistance(e.rollingResistance);
			e.ball->OnContactPersisted(e.layer, e.materialName);
			break;

		case Type::AreaBallAdded:
			e.ball->OnContactAdded(e.layer, kNoMaterialName, e.velocity2, e.position, e.normal);
			break;

		case Type::AreaBallPersisted:
			e.ball->OnContactPersisted(e.layer, kNoMaterialName);
			break;

		case Type::BallPinAdded:
			// ピンにボールの現在速度を通知し、ボールにはピンに当たったことを通知する
			if (e.pin1) e.pin1->OnHit(e.velocity1);
			if (e.ball) e.ball->OnHitPin();
			break;

		case Type::PinPinAdded:
			// 速く動いている側の速度を基準に、もう一方に通知（既に当たっている方は、OnHit 側で無視される）
			if (e.velocity1.LengthSq() > e.velocity2.LengthSq())
			{
				e.pin2->OnHit(e.velocity1);
			}
			else
			{
				e.pin1->OnHit(e.velocity2);
			}
			break;
		}
	}

#ifdef THROW_DEBUG_LOG
	// 接触イベント1つぶんをログに出す（tag: RAW=受け取った順、SORTED=並べ替えたあと）
	void LogEvent(const char* tag, const GameContactEvent& e)
	{
		THROW_LOG("  %s type=%d body=%u,%u sub=%u,%u pin=%d,%d vel1=%.9g,%.9g,%.9g vel2=%.9g,%.9g,%.9g",
			tag, static_cast<int>(e.type), e.bodyID1, e.bodyID2, e.subShapeID1, e.subShapeID2,
			e.pin1 ? e.pin1->GetPinIndex() : -1, e.pin2 ? e.pin2->GetPinIndex() : -1,
			e.velocity1.GetX(), e.velocity1.GetY(), e.velocity1.GetZ(),
			e.velocity2.GetX(), e.velocity2.GetY(), e.velocity2.GetZ());
	}
#endif
}

// ============================================================
// 接触した瞬間
// ============================================================

void GameContactListener::OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	using Type = GameContactEvent::Type;

	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;

	const JPH::RVec3 worldContactPoint = GetWorldContactPoint(inManifold);
	const ContactPair pair = MakeContactPair(inBody1, inBody2, inManifold.mSubShapeID1, inManifold.mSubShapeID2, inManifold.mWorldSpaceNormal);

	if (pair.layer1 == Layers::TERRAIN && pair.layer2 == Layers::BOWLINGBALL)
	{
		// 地形 & ボール
		BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2);
		const TerrainMaterialInfo terrain = ApplyTerrainMaterial(*pair.body1, pair.subShapeID1, ioSettings);

		if (terrain.material && ball)
		{
			// ボールの進行方向と法線（地形 -> ボール）が同じ向きなら、段差下の壁などの誤接触とみなしてイベントを投げない
			const JPH::Vec3 ballVel = pair.body2->GetLinearVelocity();
			if (ballVel.LengthSq() > kMinBallSpeedSqForNormalCheck)
			{
				const float dirDotNormal = ballVel.Normalized().Dot(pair.normal);
				if (dirDotNormal >= kIgnoreTerrainNormalDot)
				{
					return;
				}
			}

			GameContactEvent contactEvent = MakeEvent(Type::TerrainBallAdded, pair, worldContactPoint);
			contactEvent.ball = ball;
			contactEvent.materialName = terrain.material->GetDebugName();
			contactEvent.hasRollingResistance = terrain.hasRollingResistance;
			contactEvent.rollingResistance = terrain.rollingResistance;
			PushEvent(contactEvent);
		}
	}
	else if ((pair.layer1 == Layers::FINISHAREA || pair.layer1 == Layers::SPEEDUPAREA) && pair.layer2 == Layers::BOWLINGBALL)
	{
		// ゴール・加速エリア & ボール
		if (BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2))
		{
			GameContactEvent contactEvent = MakeEvent(Type::AreaBallAdded, pair, worldContactPoint);
			contactEvent.ball = ball;
			PushEvent(contactEvent);
		}
	}
	else if (pair.layer1 == Layers::BOWLINGBALL && pair.layer2 == Layers::BOWLINGPIN)
	{
		// ボール & ピン
		BowlingBall* ball = GetGameObject<BowlingBall>(pair.body1);
		PinBase* pin = GetGameObject<PinBase>(pair.body2);

		if (ball || pin)
		{
			GameContactEvent contactEvent = MakeEvent(Type::BallPinAdded, pair, worldContactPoint);
			contactEvent.ball = ball;
			contactEvent.pin1 = pin;
			PushEvent(contactEvent);
		}
	}
	else if (pair.layer1 == Layers::BOWLINGPIN && pair.layer2 == Layers::BOWLINGPIN)
	{
		// ピン & ピン：どちらもあり、一定以上の相対速度で衝突した場合のみ連鎖ヒットさせる
		PinBase* pin1 = GetGameObject<PinBase>(pair.body1);
		PinBase* pin2 = GetGameObject<PinBase>(pair.body2);

		if (pin1 && pin2)
		{
			const JPH::Vec3 relVel = pair.body1->GetLinearVelocity() - pair.body2->GetLinearVelocity();
			if (relVel.LengthSq() > kMinPinChainSpeedSq)
			{
				GameContactEvent contactEvent = MakeEvent(Type::PinPinAdded, pair, worldContactPoint);
				contactEvent.pin1 = pin1;
				contactEvent.pin2 = pin2;
				PushEvent(contactEvent);
			}
		}
	}
}

// ============================================================
// 接触し続けている間
// ============================================================

void GameContactListener::OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings)
{
	using Type = GameContactEvent::Type;

	// 接触点が存在するか確認
	if (inManifold.mRelativeContactPointsOn1.empty()) return;

	const JPH::RVec3 worldContactPoint = GetWorldContactPoint(inManifold);
	const ContactPair pair = MakeContactPair(inBody1, inBody2, inManifold.mSubShapeID1, inManifold.mSubShapeID2, inManifold.mWorldSpaceNormal);

	if (pair.layer1 == Layers::TERRAIN && pair.layer2 == Layers::BOWLINGBALL)
	{
		// 地形 & ボール
		BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2);
		const TerrainMaterialInfo terrain = ApplyTerrainMaterial(*pair.body1, pair.subShapeID1, ioSettings);

		if (terrain.material && ball)
		{
			GameContactEvent contactEvent = MakeEvent(Type::TerrainBallPersisted, pair, worldContactPoint);
			contactEvent.ball = ball;
			contactEvent.materialName = terrain.material->GetDebugName();
			contactEvent.hasRollingResistance = terrain.hasRollingResistance;
			contactEvent.rollingResistance = terrain.rollingResistance;
			PushEvent(contactEvent);
		}
	}
	else if ((pair.layer1 == Layers::FINISHAREA || pair.layer1 == Layers::SPEEDUPAREA) && pair.layer2 == Layers::BOWLINGBALL)
	{
		// ゴール・加速エリア & ボール
		if (BowlingBall* ball = GetGameObject<BowlingBall>(pair.body2))
		{
			GameContactEvent contactEvent = MakeEvent(Type::AreaBallPersisted, pair, worldContactPoint);
			contactEvent.ball = ball;
			PushEvent(contactEvent);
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

// ============================================================
// イベントの通知
// ============================================================

void GameContactListener::DispatchEvents()
{
	// コールバックで溜まったイベントを取り出す
	m_dispatchEvents.clear();
	{
		std::lock_guard<std::mutex> lock(m_eventMutex);
		m_dispatchEvents.swap(m_events);
	}

	if (m_dispatchEvents.empty()) return;

#ifdef THROW_DEBUG_LOG
	if (ThrowDebugLog::IsActive())
	{
		THROW_LOG("EVENTS count=%d", static_cast<int>(m_dispatchEvents.size()));
		for (const GameContactEvent& e : m_dispatchEvents) LogEvent("RAW", e);
	}
#endif

	// スレッドの実行順や、実行のたびに変わる BodyID に左右されないよう、ピン番号などで並べ替える
	// （同じキーのイベントは、溜まった順を保つ）
	const auto sortKey = [](const GameContactEvent& e)
		{
			return std::make_tuple(
				e.type,
				e.pin1 ? e.pin1->GetPinIndex() : -1,
				e.pin2 ? e.pin2->GetPinIndex() : -1,
				e.subShapeID1,
				e.subShapeID2);
		};

	std::stable_sort(m_dispatchEvents.begin(), m_dispatchEvents.end(),
		[&](const GameContactEvent& a, const GameContactEvent& b)
		{
			return sortKey(a) < sortKey(b);
		});

#ifdef THROW_DEBUG_LOG
	if (ThrowDebugLog::IsActive())
	{
		for (const GameContactEvent& e : m_dispatchEvents) LogEvent("SORTED", e);
	}
#endif

	for (const GameContactEvent& contactEvent : m_dispatchEvents)
	{
		DispatchEvent(contactEvent);
	}

	m_dispatchEvents.clear();
}

void GameContactListener::PushEvent(const GameContactEvent& contactEvent)
{
	std::lock_guard<std::mutex> lock(m_eventMutex);
	m_events.push_back(contactEvent);
}
