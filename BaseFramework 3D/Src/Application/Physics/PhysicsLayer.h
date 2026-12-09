#pragma once

// ============================================================
// レイヤーの定義
// ============================================================
namespace Layers
{
	// オブジェクトレイヤー（細かな分類）
	inline constexpr JPH::ObjectLayer TERRAIN = 0;
	inline constexpr JPH::ObjectLayer FINISHAREA = 1;
	inline constexpr JPH::ObjectLayer SPEEDUPAREA = 2;
	inline constexpr JPH::ObjectLayer BOWLINGBALL = 3;
	inline constexpr JPH::ObjectLayer BOWLINGPIN = 4;
	inline constexpr JPH::ObjectLayer NUM_LAYERS = 5;

	// ブロードフェーズレイヤー（大雑把な分類）
	inline constexpr JPH::BroadPhaseLayer BP_NON_MOVING(0);
	inline constexpr JPH::BroadPhaseLayer BP_MOVING(1);
	inline constexpr JPH::uint BP_NUM_LAYERS = 2;
}

// ============================================================
// 汎用レイヤーフィルター（Jolt 用。レイキャストなどで使う）
// ============================================================

// 歩行・接地判定用（TERRAIN や将来の動く床のみを通す）
class GroundObjectFilter : public JPH::ObjectLayerFilter
{
public:
	bool ShouldCollide(JPH::ObjectLayer inLayer) const override
	{
		// 地形判定に含めたいレイヤーを追加・管理する
		return inLayer == Layers::TERRAIN;
		// 将来例: || inLayer == Layers::MOVING_FLOOR;
	}
};

// 地形（壁・床など）を除外して、編集対象オブジェクト（ピン・ギミック等）のみを検出するフィルター
class NonGroundObjectFilter : public JPH::ObjectLayerFilter
{
public:
	bool ShouldCollide(JPH::ObjectLayer inLayer) const override
	{
		// 地形レイヤー以外のオブジェクト（ピン・ギミック・プレイヤー等）のみ true を返す
		return inLayer != Layers::TERRAIN;
	}
};

// 物理・ギミック用（センサーや不可視判定を除外したいレイキャスト用）
class SolidOnlyObjectFilter : public JPH::ObjectLayerFilter
{
public:
	bool ShouldCollide(JPH::ObjectLayer inLayer) const override
	{
		return inLayer != Layers::FINISHAREA && inLayer != Layers::SPEEDUPAREA;
	}
};

// ============================================================
// ボディフィルター
// ============================================================

// 追加型ボディフィルター（追加したボディだけ、または追加したボディ以外だけを対象にする）
class AdditionTypeBodyFilter : public JPH::BodyFilter
{
public:

	// isCollide が true なら追加したボディだけが対象、false なら追加したボディ以外が対象
	explicit AdditionTypeBodyFilter(bool isCollide) : m_isCollide(isCollide) {}

	// ボディを追加する（同じ ID は重複して追加しない。BodyID が固定のため、同じ ID を繰り返し追加しうる）
	void AddBody(const JPH::BodyID& id)
	{
		if (std::find(m_bodyIDList.begin(), m_bodyIDList.end(), id) != m_bodyIDList.end()) return;

		m_bodyIDList.push_back(id);
	}

	// 後から変更したいとき用
	void SetIsCollide(bool isCollide) { m_isCollide = isCollide; }

	bool ShouldCollide(const JPH::BodyID& inBodyID) const override
	{
		// リストに見つかれば m_isCollide、見つからなければその反対
		const bool isListed = std::find(m_bodyIDList.begin(), m_bodyIDList.end(), inBodyID) != m_bodyIDList.end();
		return isListed ? m_isCollide : !m_isCollide;
	}

private:

	bool m_isCollide;
	std::vector<JPH::BodyID> m_bodyIDList;
};

// ============================================================
// オブジェクトレイヤー同士の衝突判定フィルター
// 「プレイヤー同士は当たるか？」「床と床は当たるか？」などを判定する
// ============================================================
class ObjectLayerPairFilterImpl : public JPH::ObjectLayerPairFilter
{
public:

	ObjectLayerPairFilterImpl()
	{
		// 衝突する組み合わせを登録する（順序は問わない。登録した組み合わせは、左右どちらから判定しても同じ結果になる）
		SetCollide(Layers::TERRAIN, Layers::BOWLINGBALL);		// 地形は動くものと当たる
		SetCollide(Layers::TERRAIN, Layers::BOWLINGPIN);
		SetCollide(Layers::FINISHAREA, Layers::BOWLINGBALL);	// エリアはボールとだけ当たる
		SetCollide(Layers::SPEEDUPAREA, Layers::BOWLINGBALL);
		SetCollide(Layers::BOWLINGBALL, Layers::BOWLINGBALL);
		SetCollide(Layers::BOWLINGBALL, Layers::BOWLINGPIN);
		SetCollide(Layers::BOWLINGPIN, Layers::BOWLINGPIN);
	}

	bool ShouldCollide(JPH::ObjectLayer inObject1, JPH::ObjectLayer inObject2) const override
	{
		// 未登録のレイヤーは当たらない
		if (inObject1 >= Layers::NUM_LAYERS || inObject2 >= Layers::NUM_LAYERS) return false;

		return m_collide[inObject1][inObject2];
	}

private:

	void SetCollide(JPH::ObjectLayer layer1, JPH::ObjectLayer layer2)
	{
		m_collide[layer1][layer2] = true;
		m_collide[layer2][layer1] = true;
	}

	bool m_collide[Layers::NUM_LAYERS][Layers::NUM_LAYERS] = {};
};

// ============================================================
// オブジェクトレイヤーとブロードフェーズの仲介役
// 「このオブジェクトレイヤーは、どっちの大雑把グループに属するか」を Jolt に教える
// ============================================================
class BPLayerInterfaceImpl : public JPH::BroadPhaseLayerInterface
{
public:

	BPLayerInterfaceImpl()
	{
		// マッピングの登録（オブジェクトレイヤーを追加したら、ここにも登録する）
		m_objectToBroadPhase[Layers::TERRAIN] = Layers::BP_NON_MOVING;
		m_objectToBroadPhase[Layers::FINISHAREA] = Layers::BP_NON_MOVING;
		m_objectToBroadPhase[Layers::SPEEDUPAREA] = Layers::BP_NON_MOVING;
		m_objectToBroadPhase[Layers::BOWLINGBALL] = Layers::BP_MOVING;
		m_objectToBroadPhase[Layers::BOWLINGPIN] = Layers::BP_MOVING;
	}

	JPH::uint GetNumBroadPhaseLayers() const override
	{
		return Layers::BP_NUM_LAYERS;
	}

	JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer inLayer) const override
	{
		JPH_ASSERT(inLayer < Layers::NUM_LAYERS);
		return m_objectToBroadPhase[inLayer];
	}

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
	const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer inLayer) const override
	{
		switch ((JPH::BroadPhaseLayer::Type)inLayer)
		{
		case (JPH::BroadPhaseLayer::Type)Layers::BP_NON_MOVING:	return "NON_MOVING";
		case (JPH::BroadPhaseLayer::Type)Layers::BP_MOVING:		return "MOVING";
		default:												return "INVALID";
		}
	}
#endif

private:

	JPH::BroadPhaseLayer m_objectToBroadPhase[Layers::NUM_LAYERS];
};

// ============================================================
// オブジェクトレイヤーとブロードフェーズレイヤーの衝突判定フィルター
// 高速化のため、大雑把グループ同士でそもそも衝突する可能性があるかを判定する
// ============================================================
class ObjectVsBroadPhaseLayerFilterImpl : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:

	bool ShouldCollide(JPH::ObjectLayer inLayer1, JPH::BroadPhaseLayer inLayer2) const override
	{
		switch (inLayer1)
		{
		case Layers::TERRAIN:
		case Layers::FINISHAREA:
		case Layers::SPEEDUPAREA:
			return inLayer2 == Layers::BP_MOVING;	// 動かないグループは、動くグループとだけ衝突する
		case Layers::BOWLINGBALL:
		case Layers::BOWLINGPIN:
			return true;							// 動くグループは、何とでも衝突する
		default:
			return false;
		}
	}
};