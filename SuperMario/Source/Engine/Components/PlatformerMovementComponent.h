#pragma once

#include "ActorComponent.h"
#include "CollisionSystem.h"

class UBoxComponent;

enum class EMovementMode
{
	Walking,	// on the ground
	Falling		// in the air
};

/*
	UPlatformerMovementComponent - moves the owner's UBoxComponent with gravity, horizontal
	acceleration and jumping, colliding through FCollisionSystem (DuringPhysics).

	The order of operations mirrors the legacy CMario::Update so ported characters keep their feel:
		vy += ay * dt;  vx += ax * dt;  clamp |vx| to |MaxSpeed|;  bOnGround = false;
		sweep and resolve (a hit from above sets bOnGround, blocking hits zero that axis).
	Units: px, ms (velocities px/ms, accelerations px/ms^2), like the legacy constants.
*/
class UPlatformerMovementComponent : public UActorComponent, public ICollisionSource
{
public:
	UPlatformerMovementComponent();

	// The box to move; defaults to the owner's first UBoxComponent.
	UBoxComponent* UpdatedBox = nullptr;

	FVector2D Velocity;
	float Gravity = 0.002f;			// legacy MARIO_GRAVITY
	float Acceleration = 0.0f;		// horizontal, px/ms^2 (sign = direction)
	float MaxSpeed = 0.0f;			// horizontal cap (signed, like the legacy maxVx)
	float JumpSpeed = 0.5f;			// legacy MARIO_JUMP_SPEED_Y

	bool IsMovingOnGround() const { return bOnGround; }
	EMovementMode GetMovementMode() const { return bOnGround ? EMovementMode::Walking : EMovementMode::Falling; }
	bool IsTouchingWall() const { return bTouchingWall; }

	// Accelerate towards Direction (-1, 0, 1) up to Speed.
	void SetMoveInput(float Direction, float Speed, float InAcceleration);
	// Jump if on the ground. Returns true when it jumped.
	bool Jump();

	void BeginPlay() override;
	void TickComponent(float DeltaMs) override;

	// ICollisionSource
	FBox2D GetCollisionBox() const override;
	FVector2D GetCollisionVelocity() const override { return Velocity; }
	FVector2D GetCollisionPosition() const override;
	void SetCollisionPosition(const FVector2D& Position) override;
	const ICollider* GetSelfCollider() const override;
	void OnNoCollision(float DeltaMs) override;
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	bool bOnGround = false;
	bool bTouchingWall = false;
};
