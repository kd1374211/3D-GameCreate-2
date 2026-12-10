#pragma once

// 決まった ID でボディを作るための、ID の割り当て。
// Jolt は、接触を解く順番を BodyID から決めるので、毎回同じ ID にすると、結果が毎回同じになる。
// 自動で割り当てられる ID は小さい番号から使われるので、ここでは大きい番号を使って、ぶつからないようにする。
// 番号は、PhysicsWorld の最大ボディ数（kMaxBodyCount）未満にすること
namespace PhysicsBodyIDs
{
	inline constexpr JPH::uint8 kSequenceNumber = 1;

	// 物理ワールドが持てるボディの最大数（PhysicsWorld の上限と共通）
	inline constexpr JPH::uint32 kMaxBodyCount = 1024;

	// --- 番号の割り当て（各範囲の開始番号） ---
	inline constexpr JPH::uint32 kPlayerIndex = 512;
	inline constexpr JPH::uint32 kPinBeginIndex = 513;			// 513〜599（ピンプールの通し番号 0〜）
	inline constexpr JPH::uint32 kIslandIndex = 600;
	inline constexpr JPH::uint32 kDecorationBeginIndex = 601;	// 601〜699
	inline constexpr JPH::uint32 kMainTerrainIndex = 700;
	inline constexpr JPH::uint32 kGimmickBeginIndex = 701;		// 701〜999（レーン内のギミックの順番 0〜）
	inline constexpr JPH::uint32 kGimmickEndIndex = 1000;		// ギミックの範囲の終端（この番号は含まない）

	// --- 各範囲に入る最大数 ---
	inline constexpr JPH::uint32 kPinMaxCount = kIslandIndex - kPinBeginIndex;
	inline constexpr JPH::uint32 kDecorationMaxCount = kMainTerrainIndex - kDecorationBeginIndex;
	inline constexpr JPH::uint32 kGimmickMaxCount = kGimmickEndIndex - kGimmickBeginIndex;

	// --- 並びのチェック（範囲が重なったり、最大ボディ数を超えたりしたらビルドエラーにする） ---
	static_assert(kPlayerIndex < kPinBeginIndex, "プレイヤーの番号が、ピンの範囲と重なっている");
	static_assert(kPinBeginIndex < kIslandIndex, "ピンの範囲が、島の番号と重なっている");
	static_assert(kIslandIndex < kDecorationBeginIndex, "島の番号が、デコレーションの範囲と重なっている");
	static_assert(kDecorationBeginIndex < kMainTerrainIndex, "デコレーションの範囲が、メイン地形の番号と重なっている");
	static_assert(kMainTerrainIndex < kGimmickBeginIndex, "メイン地形の番号が、ギミックの範囲と重なっている");
	static_assert(kGimmickEndIndex <= kMaxBodyCount, "ギミックの範囲が、最大ボディ数を超えている");

	inline JPH::BodyID Make(JPH::uint32 index)
	{
		return JPH::BodyID(index, kSequenceNumber);
	}

	// --- 範囲チェック（index は、それぞれの範囲内での 0 始まりの番号） ---
	inline constexpr bool IsValidPinIndex(int index)
	{
		return index >= 0 && static_cast<JPH::uint32>(index) < kPinMaxCount;
	}

	inline constexpr bool IsValidDecorationIndex(int index)
	{
		return index >= 0 && static_cast<JPH::uint32>(index) < kDecorationMaxCount;
	}

	inline constexpr bool IsValidGimmickIndex(int index)
	{
		return index >= 0 && static_cast<JPH::uint32>(index) < kGimmickMaxCount;
	}
}