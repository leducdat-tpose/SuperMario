#pragma once

#include "Actor.h"
#include "CollisionSystem.h"

class UBoxComponent;

/*
	ABoxMoverActor - base of the small actors moved from the legacy code that move one box by its
	velocity and collide like the legacy CCollision::Process (coin, goomba, mushroom, ...).

	- The velocity lives in the box component (UBoxComponent::Velocity), so every reader (proxies,
	  other movers' relative sweeps) sees the current value, as with the legacy vx/vy fields.
	- IntegrateVelocity is the legacy "vy += ay * dt; vx += ax * dt"; MoveAndCollide is the legacy
	  "CCollision::Process(this, dt, coObjects)" against UWorld::GatherColliders.
	- Subclasses implement OnCollisionHit (the legacy OnCollisionWith) and may gate scanning (CanScan,
	  the legacy IsCollidable) with bCanScan.
	- Nothing runs by itself: a subclass's Tick does the legacy Update, calling IntegrateVelocity (or
	  assigning Velocity() where the legacy code assigned it, like the coin) and MoveAndCollide.
*/
class ABoxMoverActor : public AActor, public ICollisionSource
{
public:
	ABoxMoverActor();

	FVector2D GetDebugVelocity() const override;
	void SetDebugVelocity(const FVector2D& InVelocity) override;

	// ICollisionSource
	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override;
	FVector2D GetCollisionPosition() const override { return GetActorLocation(); }
	void SetCollisionPosition(const FVector2D& Position) override { SetActorLocation(Position); }
	const ICollider* GetSelfCollider() const override;
	bool IsSourceActive() const override { return !IsPendingKill(); }
	bool CanScan() const override { return bCanScan; }
	void OnNoCollision(float DeltaMs) override;

protected:
	FVector2D& Velocity();
	const FVector2D& Velocity() const;
	void IntegrateVelocity(float DeltaMs);
	void MoveAndCollide(float DeltaMs);

	UBoxComponent* Box = nullptr;
	FVector2D Accel;
	bool bCanScan = true;
};
