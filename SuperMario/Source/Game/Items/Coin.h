#pragma once

#include "Actor.h"
#include "CollisionSystem.h"
#include "GameplayInterfaces.h"

class UBoxComponent;

#define ID_ANI_COIN 11000
#define COIN_GRAVITY	0.014f
#define TIME_FLY_UP		200
#define COIN_BBOX_WIDTH 10
#define COIN_BBOX_HEIGHT 16

/*
	ACoin - a coin (moved from the legacy CCoin, same behaviour and state-log values).

	Three kinds, chosen right after spawning (see FItemFactory and the scene loader):
	- placed in the level: stands still until the player picks it up;
	- popped out of a lucky box (InitFromLuckyBox): flies up for TIME_FLY_UP ms, falls back and
	  vanishes with a 100-point effect when it lands on a lucky box;
	- shown by a gold brick (SetOwnedByBrick): picking it up only hides it, the brick asks
	  IsCollected() and removes it (Destroy) when it turns back.
	Legacy objects (the player) see it through its CActorProxy; IPickup is its player-facing role.
*/
class ACoin : public AActor, public ICollisionSource, public IPickup
{
public:
	ACoin();

	void InitFromLuckyBox();
	void SetOwnedByBrick() { bOwnedByBrick = true; }
	bool IsCollected() const { return bCollected; }

	void Tick(float DeltaMs) override;
	void Render() const override;
	FVector2D GetDebugVelocity() const override { return Velocity; }
	void SetDebugVelocity(const FVector2D& InVelocity) override;

	// IPickup
	void OnPickedUp(CMario* Player, CCollisionEvent* Event) override;

	// ICollisionSource (the legacy CCollision::Process of CCoin)
	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override { return Velocity; }
	FVector2D GetCollisionPosition() const override { return GetActorLocation(); }
	void SetCollisionPosition(const FVector2D& Position) override { SetActorLocation(Position); }
	const ICollider* GetSelfCollider() const override;
	bool IsSourceActive() const override { return !IsPendingKill(); }
	void OnNoCollision(float DeltaMs) override;
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	UBoxComponent* Box = nullptr;
	// Like the legacy vx/vy: assigned from the acceleration every step (velocity = accel * dt).
	FVector2D Velocity;
	FVector2D Accel;
	unsigned long long FlyStartMs = 0;
	bool bFlyingUp = false;
	bool bOwnedByBrick = false;
	bool bCollected = false;
};
