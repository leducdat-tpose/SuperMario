#pragma once

#include "Object.h"
#include "EngineTypes.h"
#include "MathTypes.h"

class AActor;

/*
	UActorComponent - logic attached to an actor.

	Lifecycle (driven by the owner and the world):
		created by AActor::CreateComponent  ->  OnRegister (when the actor enters the world)
		->  BeginPlay  ->  TickComponent every step (if bCanEverTick)  ->  EndPlay
	Components tick right after their owner, in the component's own tick group.
*/
class UActorComponent : public UObject
{
public:
	AActor* GetOwner() const { return Owner; }
	bool HasBegunPlay() const { return bHasBegunPlay; }

	virtual void OnRegister() {}
	virtual void BeginPlay() {}
	virtual void EndPlay(EEndPlayReason Reason) {}
	virtual void TickComponent(float DeltaMs) {}

	bool bCanEverTick = false;
	ETickGroup TickGroup = ETickGroup::PrePhysics;

private:
	friend class AActor;

	AActor* Owner = nullptr;
	bool bHasBegunPlay = false;
};

/*
	USceneComponent - a component with a location relative to its parent (attachment).
	Without a parent, the relative location is the world location.
*/
class USceneComponent : public UActorComponent
{
public:
	FVector2D GetRelativeLocation() const { return RelativeLocation; }
	void SetRelativeLocation(const FVector2D& Location) { RelativeLocation = Location; }

	FVector2D GetWorldLocation() const
	{
		return Parent != nullptr ? Parent->GetWorldLocation() + RelativeLocation : RelativeLocation;
	}
	void SetWorldLocation(const FVector2D& Location)
	{
		RelativeLocation = Parent != nullptr ? Location - Parent->GetWorldLocation() : Location;
	}

	// Follow Parent at Offset. Pass nullptr to detach (the world location is kept).
	void AttachTo(USceneComponent* InParent, const FVector2D& Offset = FVector2D())
	{
		if (InParent == nullptr)
		{
			RelativeLocation = GetWorldLocation();
			Parent = nullptr;
			return;
		}
		Parent = InParent;
		RelativeLocation = Offset;
	}

	USceneComponent* GetAttachParent() const { return Parent; }

private:
	FVector2D RelativeLocation;
	USceneComponent* Parent = nullptr;
};
