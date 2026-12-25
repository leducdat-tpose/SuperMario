#pragma once

#include <vector>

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
	bool bHasEndedPlay = false;
};

/*
	USceneComponent - a component with a location relative to its parent (attachment).
	Without a parent, the relative location is the world location.

	Attachment may cross actors (a held shell follows the player's hand). When a parent goes away,
	its children are detached and keep their world location, so no child points at a freed parent.
*/
class USceneComponent : public UActorComponent
{
public:
	~USceneComponent() override;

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

	// Follow InParent at Offset. Pass nullptr to detach (the world location is kept). Returns false
	// (and changes nothing) when the attachment would create a cycle.
	bool AttachTo(USceneComponent* InParent, const FVector2D& Offset = FVector2D());

	USceneComponent* GetAttachParent() const { return Parent; }
	const std::vector<USceneComponent*>& GetAttachChildren() const { return Children; }

private:
	void Detach();

	FVector2D RelativeLocation;
	USceneComponent* Parent = nullptr;
	std::vector<USceneComponent*> Children;
};
