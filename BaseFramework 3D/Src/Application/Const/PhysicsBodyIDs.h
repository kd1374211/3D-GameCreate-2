#pragma once

// 決まった ID でボディを作るための、ID の割り当て。
// Jolt は、接触を解く順番を BodyID から決めるので、毎回同じ ID にすると、結果が毎回同じになる。
// 自動で割り当てられる ID は小さい番号から使われるので、ここでは大きい番号を使って、ぶつからないようにする。
// 番号は最大ボディ数（kMaxBodyCount）未満にすること
namespace PhysicsBodyIDs
{
	inline constexpr JPH::uint8 SequenceNumber = 1;

	// 物理ワールドが持てるボディの最大数
	inline constexpr JPH::uint32 MaxBodyCount = 1024;

	// --- 番号の割り当て（各範囲の開始番号） ---
	inline constexpr JPH::uint32 PlayerIndex = 512;
	inline constexpr JPH::uint32 PinBeginIndex = 513;			// 513〜599（ピンプールの通し番号 0〜）
	inline constexpr JPH::uint32 IslandIndex = 600;
	inline constexpr JPH::uint32 DecorationBeginIndex = 601;	// 601〜699
	inline constexpr JPH::uint32 MainTerrainIndex = 700;
	inline constexpr JPH::uint32 GimmickBeginIndex = 701;		// 701〜999（レーン内のギミックの順番 0〜）
	inline constexpr JPH::uint32 GimmickEndIndex = 1000;		// ギミックの範囲の終端（この番号は含まない）

	// --- 各範囲に入る最大数 ---
	inline constexpr JPH::uint32 kPinMaxCount = IslandIndex - PinBeginIndex;
	inline constexpr JPH::uint32 kDecorationMaxCount = MainTerrainIndex - DecorationBeginIndex;
	inline constexpr JPH::uint32 kGimmickMaxCount = GimmickEndIndex - GimmickBeginIndex;

	inline JPH::BodyID Make(JPH::uint32 index)
	{
		return JPH::BodyID(index, SequenceNumber);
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