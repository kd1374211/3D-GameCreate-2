#pragma once

// ゲーム用の接触リスナー（Jolt から自動で呼ばれる）
class GameContactListener : public JPH::ContactListener
{
public:

	// 2つの物体が接触した瞬間に Jolt から自動で呼ばれる
	void OnContactAdded(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override;

	// 2つの物体が接触し続けている間に Jolt から自動で呼ばれる
	void OnContactPersisted(const JPH::Body& inBody1, const JPH::Body& inBody2, const JPH::ContactManifold& inManifold, JPH::ContactSettings& ioSettings) override;

	// そもそも当たっていないことにしたい場合
	JPH::ValidateResult OnContactValidate(const JPH::Body& inBody1, const JPH::Body& inBody2, JPH::RVec3Arg inBaseOffset, const JPH::CollideShapeResult& inCollisionResult) override;
};