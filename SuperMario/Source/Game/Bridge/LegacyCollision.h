#pragma once

#include "CollisionSystem.h"

class CGameObject;
struct CCollisionEvent;

/*
	Bridge between the legacy CGameObject collision interface and FCollisionSystem.

	FLegacyCollider makes a legacy object a target for FCollisionSystem (new actors collide with the
	old level geometry, blocks and enemies). FLegacySource lets FCollisionSystem move a legacy object
	(used by the parity test that proves FCollisionSystem == CCollision, and for migrating classes).
*/
class FLegacyCollider : public ICollider
{
public:
	explicit FLegacyCollider(CGameObject* InObject) : Object(InObject) {}

	CGameObject* GetLegacyObject() const { return Object; }

	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override;
	bool IsBlockingCollider() const override;
	bool IsColliderActive() const override;
	bool IsColliderDeleted() const override;
	bool AcceptsHit(float NormalX, float NormalY) const override;

private:
	CGameObject* Object;
};

class FLegacySource : public ICollisionSource
{
public:
	explicit FLegacySource(CGameObject* InObject, const ICollider* InSelf = nullptr) : Object(InObject), Self(InSelf) {}

	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override;
	FVector2D GetCollisionPosition() const override;
	void SetCollisionPosition(const FVector2D& Position) override;
	const ICollider* GetSelfCollider() const override { return Self; }
	bool IsSourceActive() const override;
	bool CanScan() const override;
	void OnNoCollision(float DeltaMs) override;
	// Delivered to the legacy OnCollisionWith as a CCollisionEvent (only hits on legacy colliders;
	// hits on new-framework colliders reach legacy code through proxies, not here).
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	CGameObject* Object;
	const ICollider* Self;
};
