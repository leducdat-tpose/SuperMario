#pragma once

#include <functional>

#include "ActorComponent.h"
#include "CollisionSystem.h"
#include "Delegate.h"

/*
	UBoxComponent - an axis-aligned collision box centred on the component's world location.

	It is a collider for FCollisionSystem (other boxes and legacy objects hit it) and the box that
	a movement component sweeps. OnComponentHit is broadcast for every hit this box makes while
	moving (blocking and non-blocking, in the legacy callback order).
*/
class UBoxComponent : public USceneComponent, public ICollider
{
public:
	// Whole pixels. The box is placed like the legacy GetBoundingBox (l = x - W / 2 with an integer
	// W, so the half is rounded down for odd sizes; r = l + W), bit-identical to the legacy box.
	FVector2D BoxSize = FVector2D(16.0f, 16.0f);
	// false: the half size is not rounded (a legacy object whose box size was a float).
	bool bLegacyIntegerHalf = true;
	// Placed by its left/top edge instead of its centre: Min = location + MinOffset, Max = Min + BoxSize
	// (a legacy box that was not centred on the object, like the platform's).
	bool bUseMinOffset = false;
	// Symmetric float edges: Min = centre - size / 2, Max = centre + size / 2 (the legacy portal).
	bool bSymmetric = false;
	FVector2D MinOffset;
	// One-way from above: only a hit with normal (0, -1) counts (something landing on it), like the
	// legacy soft platform.
	bool bOneWayTop = false;
	bool bBlocking = true;
	// Optional: decides blocking live instead of bBlocking (an owner whose blocking depends on its
	// state, like the player: blocking while alive and not untouchable).
	std::function<bool()> BlockingQuery;
	bool bCollisionEnabled = true;
	// Velocity of the box this step (px/ms), used by other movers' relative sweeps like the legacy vx/vy
	// fields, which keep their value from step to step. Set by the movement component that moves the
	// box. A box moved by code (held, carried, scripted) must call SetKinematicVelocity every step it
	// moves and set it back to zero when it stops, otherwise others see a stale or zero velocity.
	FVector2D Velocity;
	void SetKinematicVelocity(const FVector2D& InVelocity) { Velocity = InVelocity; }

	TMulticastDelegate<void(const FHitResult&)> OnComponentHit;

	// ICollider
	FBox2D GetCollisionBox() const override
	{
		FVector2D Center = GetWorldLocation();
		if (bSymmetric) return FBox2D(FVector2D(Center.X - BoxSize.X / 2, Center.Y - BoxSize.Y / 2), FVector2D(Center.X + BoxSize.X / 2, Center.Y + BoxSize.Y / 2));
		if (bUseMinOffset)
		{
			FVector2D Min(Center.X + MinOffset.X, Center.Y + MinOffset.Y);
			return FBox2D(Min, FVector2D(Min.X + BoxSize.X, Min.Y + BoxSize.Y));
		}
		FVector2D Min = bLegacyIntegerHalf
			? FVector2D(Center.X - (float)((int)BoxSize.X / 2), Center.Y - (float)((int)BoxSize.Y / 2))
			: FVector2D(Center.X - BoxSize.X / 2, Center.Y - BoxSize.Y / 2);
		return FBox2D(Min, FVector2D(Min.X + BoxSize.X, Min.Y + BoxSize.Y));
	}
	FVector2D GetCollisionVelocity() const override { return Velocity; }
	bool IsBlockingCollider() const override { return BlockingQuery ? BlockingQuery() : bBlocking; }
	bool IsColliderActive() const override { return bCollisionEnabled && !IsPendingKill(); }
	bool IsColliderDeleted() const override { return IsPendingKill(); }
	bool AcceptsHit(float NormalX, float NormalY) const override { return !bOneWayTop || (NormalX == 0 && NormalY == -1); }
};
