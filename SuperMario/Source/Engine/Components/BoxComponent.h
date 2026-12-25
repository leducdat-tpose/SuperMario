#pragma once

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
	FVector2D BoxSize = FVector2D(16.0f, 16.0f);
	bool bBlocking = true;
	bool bCollisionEnabled = true;
	// Velocity of the box this step (px/ms), set by the movement component that moves it.
	FVector2D Velocity;

	TMulticastDelegate<void(const FHitResult&)> OnComponentHit;

	// ICollider
	FBox2D GetCollisionBox() const override { return FBox2D::FromCenter(GetWorldLocation(), BoxSize); }
	FVector2D GetCollisionVelocity() const override { return Velocity; }
	bool IsBlockingCollider() const override { return bBlocking; }
	bool IsColliderActive() const override { return bCollisionEnabled && !IsPendingKill(); }
	bool IsColliderDeleted() const override { return IsPendingKill(); }
};
