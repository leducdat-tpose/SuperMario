#pragma once

#include "Actor.h"
#include "CollisionSystem.h"
#include "GameplayInterfaces.h"

class UBoxComponent;

#define GOOMBA_GRAVITY 0.002f
#define GOOMBA_DIE_DEFLECT_SPEED 0.4f
#define GOOMBA_WALKING_SPEED 0.05f
#define PARAGOOMBA_FLY_SPEED 0.5f
#define GOOMBA_BBOX_WIDTH 16
#define GOOMBA_BBOX_HEIGHT 14
#define GOOMBA_BBOX_HEIGHT_DIE 7
#define PARAGOOMBA_BBOX_WIDTH 19
#define PARAGOOMBA_BBOX_HEIGHT 18
#define PARAGOOMBA_BBOX_WIDTH_FLY 19
#define PARAGOOMBA_BBOX_HEIGHT_FLY 23
#define GOOMBA_DIE_TIMEOUT 500
#define PARAGOOMBA_FLY_DELAY_TIME 2500

#define GOOMBA_STATE_WALKING 100
#define GOOMBA_STATE_DIE 200
#define PARAGOOMBA_STATE_WALKING 300
#define PARAGOOMBA_STATE_FLY 400

#define ID_ANI_GOOMBA_WALKING 5000
#define ID_ANI_GOOMBA_DIE 5001
#define ID_ANI_GOOMBA_DIE_FLIP 5002
#define ID_ANI_PARAGOOMBA_WALKING 14000
#define ID_ANI_PARAGOOMBA_FLY 14001

/*
	AGoomba - the goomba and the paragoomba (moved from the legacy CGoomba, same behaviour and
	state-log values: state codes, velocity, position).

	Walks, turns at walls, ignores other goombas; the paragoomba walks for
	PARAGOOMBA_FLY_DELAY_TIME ms, then hops (flies) and walks again when it lands. Stomped, it loses
	its wings or dies (squashed, removed after GOOMBA_DIE_TIMEOUT ms); the tail or a sliding shell
	kill it with a flip (it falls through the level, no collision as a mover).
	Legacy objects reach it through its CActorProxy: IStompable (the player), IDamageable (tail,
	shell). Velocity lives in the box component (UBoxComponent::Velocity), so every reader sees the
	current value, as with the legacy vx/vy fields.
*/
class AGoomba : public AActor, public ICollisionSource, public IStompable, public IDamageable
{
public:
	AGoomba();
	// Right after spawning (the legacy constructor's SetState).
	void Init(bool bInWings);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }
	FVector2D GetDebugVelocity() const override;
	void SetDebugVelocity(const FVector2D& InVelocity) override;

	int GetState() const { return State; }
	void SetState(int InState);

	// IStompable
	void OnStomped(CMario* Player, CCollisionEvent* Event) override;
	void OnTouchedFromSide(CMario* Player, CCollisionEvent* Event) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;

	// ICollisionSource (the legacy CCollision::Process of CGoomba)
	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override;
	FVector2D GetCollisionPosition() const override { return GetActorLocation(); }
	void SetCollisionPosition(const FVector2D& Position) override { SetActorLocation(Position); }
	const ICollider* GetSelfCollider() const override;
	bool IsSourceActive() const override { return !IsPendingKill(); }
	bool CanScan() const override { return bCollidable; }
	void OnNoCollision(float DeltaMs) override;
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	void Die(bool bFlip);
	FVector2D& Velocity();
	void UpdateBoxSize();

	UBoxComponent* Box = nullptr;
	int State = -1;
	FVector2D Accel = FVector2D(0.0f, GOOMBA_GRAVITY);
	bool bWings = false;
	bool bFlying = false;
	bool bDieFlip = false;
	bool bCollidable = true;
	int Facing = 1;	// legacy nx: never changed for a goomba (read when the paragoomba lands)
	unsigned long long DieStartMs = (unsigned long long)-1;
	unsigned long long FlyStartMs = (unsigned long long)-1;
};
