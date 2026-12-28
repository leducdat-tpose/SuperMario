#pragma once

#include <type_traits>
#include <vector>

#include "Actor.h"
#include "BoxComponent.h"
#include "CollisionSystem.h"
#include "World.h"

/*
	TBoxMover<TBase> - an actor (TBase: AActor or a subclass such as APawn) that moves one box by
	its velocity and collides like the legacy CCollision::Process.

	- The velocity lives in the box component (UBoxComponent::Velocity), so every reader (other
	  movers' relative sweeps, logs) sees the current value.
	- IntegrateVelocity is "vy += ay * dt; vx += ax * dt"; MoveAndCollide runs FCollisionSystem
	  against UWorld::GatherColliders.
	- Subclasses implement OnCollisionHit and may gate scanning (CanScan) with bCanScan.
	- Nothing runs by itself: a subclass's Tick calls IntegrateVelocity (or assigns Velocity()) and
	  MoveAndCollide.
	ABoxMoverActor (TBoxMover<AActor>) is the base of the small movers; ACharacter of the player.
*/
template <typename TBase>
class TBoxMover : public TBase, public ICollisionSource
{
	static_assert(std::is_base_of<AActor, TBase>::value, "TBase must be an AActor");

public:
	TBoxMover()
	{
		Box = this->template CreateComponent<UBoxComponent>("Box");
		Box->bBlocking = false;
		Box->AttachTo(this->GetRootComponent());
	}

	FVector2D GetDebugVelocity() const override { return Box->Velocity; }
	void SetDebugVelocity(const FVector2D& InVelocity) override { Box->Velocity = InVelocity; }

	// ICollisionSource
	FBox2D GetCollisionBox() const override { return Box->GetCollisionBox(); }
	FVector2D GetCollisionVelocity() const override { return Box->Velocity; }
	FVector2D GetCollisionPosition() const override { return this->GetActorLocation(); }
	void SetCollisionPosition(const FVector2D& Position) override { this->SetActorLocation(Position); }
	const ICollider* GetSelfCollider() const override { return Box; }
	bool IsSourceActive() const override { return !this->IsPendingKill(); }
	bool CanScan() const override { return bCanScan; }
	void OnNoCollision(float DeltaMs) override
	{
		FVector2D Location = this->GetActorLocation();
		Location.X += Box->Velocity.X * DeltaMs;
		Location.Y += Box->Velocity.Y * DeltaMs;
		this->SetActorLocation(Location);
	}

protected:
	FVector2D& Velocity() { return Box->Velocity; }
	const FVector2D& Velocity() const { return Box->Velocity; }
	void IntegrateVelocity(float DeltaMs)
	{
		Box->Velocity.Y += Accel.Y * DeltaMs;
		Box->Velocity.X += Accel.X * DeltaMs;
	}
	void MoveAndCollide(float DeltaMs)
	{
		std::vector<ICollider*> Targets;
		this->GetWorld()->GatherColliders(Targets);
		FCollisionSystem::Process(*this, DeltaMs, Targets);
	}

	UBoxComponent* Box = nullptr;
	FVector2D Accel;
	bool bCanScan = true;
};

using ABoxMoverActor = TBoxMover<AActor>;
