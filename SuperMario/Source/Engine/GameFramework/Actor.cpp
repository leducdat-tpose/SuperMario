#include "Actor.h"

#include "World.h"

AActor::AActor()
{
	// Every actor has a root component; it carries the actor's location.
	RootComponent = CreateComponent<USceneComponent>("Root");
}

AActor::~AActor() = default;

void AActor::BeginPlay()
{
	for (const auto& Component : Components)
	{
		if (!Component->bHasBegunPlay)
		{
			Component->bHasBegunPlay = true;
			Component->BeginPlay();
		}
	}
}

void AActor::EndPlay(EEndPlayReason Reason)
{
	for (const auto& Component : Components)
	{
		if (Component->bHasBegunPlay) Component->EndPlay(Reason);
	}
}

void AActor::Destroy()
{
	if (bPendingKill) return;
	if (World != nullptr) World->DestroyActor(this);
	else bPendingKill = true;
}

void AActor::RegisterAllComponents()
{
	bRegistered = true;
	for (const auto& Component : Components) RegisterComponent(Component.get());
}

void AActor::RegisterComponent(UActorComponent* Component)
{
	Component->OnRegister();
	// A component added after the actor began play starts playing at once.
	if (bHasBegunPlay && !Component->bHasBegunPlay)
	{
		Component->bHasBegunPlay = true;
		Component->BeginPlay();
	}
}

void AActor::DispatchBeginPlay()
{
	if (bHasBegunPlay) return;
	bHasBegunPlay = true;
	BeginPlay();
}

void AActor::DispatchEndPlay(EEndPlayReason Reason)
{
	if (!bHasBegunPlay || bEndPlayDispatched) return;
	bEndPlayDispatched = true;
	EndPlay(Reason);
}

void AActor::TickComponents(ETickGroup Group, float DeltaMs)
{
	// Index loop: a component may create another component while ticking.
	for (size_t i = 0; i < Components.size(); i++)
	{
		UActorComponent* Component = Components[i].get();
		if (Component->bCanEverTick && Component->TickGroup == Group && Component->bHasBegunPlay)
			Component->TickComponent(DeltaMs);
	}
}
