#pragma once

// 決まった ID でボディを作るための、ID の割り当て。
// Jolt は、接触を解く順番を BodyID から決めるので、毎回同じ ID にすると、結果が毎回同じになる。
// 自動で割り当てられる ID は小さい番号から使われるので、ここでは大きい番号を使って、ぶつからないようにする。
// 番号は、PhysicsWorld の最大ボディ数（1024）未満にすること
namespace PhysicsBodyIDs
{
	inline constexpr JPH::uint8 kSequenceNumber = 1;

	// 番号の割り当て
	inline constexpr JPH::uint32 kPlayerIndex = 512;
	inline constexpr JPH::uint32 kPinBeginIndex = 513;			// 513〜599（ピンプールの通し番号 0〜）
	inline constexpr JPH::uint32 kIslandIndex = 600;
	inline constexpr JPH::uint32 kDecorationBeginIndex = 601;	// 601〜699
	inline constexpr JPH::uint32 kMainTerrainIndex = 700;
	inline constexpr JPH::uint32 kGimmickBeginIndex = 701;		// 701〜999（レーン内のギミックの順番 0〜）

	inline JPH::BodyID Make(JPH::uint32 index)
	{
		return JPH::BodyID(index, kSequenceNumber);
	}
}