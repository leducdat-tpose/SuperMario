#include "Actor.h"

#include "Log.h"
#include "DebugIds.h"
#include "World.h"

AActor::AActor()
{
	DebugId = FDebugIds::Next();	// shared with legacy objects (see DebugIds.h)
	// Every actor has a root component; it carries the actor's location.
	RootComponent = CreateComponent<USceneComponent>("Root");
}

AActor::AActor(ENoDebugId)
{
	DebugId = 0;
	RootComponent = CreateComponent<USceneComponent>("Root");
}

AActor::~AActor() = default;

void AActor::BeginPlay()
{
	bBaseBeginPlayCalled = true;
	BeginPlayComponents();
}

void AActor::EndPlay(EEndPlayReason Reason)
{
	bBaseEndPlayCalled = true;
	EndPlayComponents(Reason);
}

void AActor::BeginPlayComponents()
{
	// Index loop: a component's BeginPlay may create another component.
	for (size_t i = 0; i < Components.size(); i++)
	{
		UActorComponent* Component = Components[i].get();
		if (!Component->bHasBegunPlay)
		{
			Component->bHasBegunPlay = true;
			Component->BeginPlay();
		}
	}
}

void AActor::EndPlayComponents(EEndPlayReason Reason)
{
	for (size_t i = 0; i < Components.size(); i++)
	{
		UActorComponent* Component = Components[i].get();
		if (Component->bHasBegunPlay && !Component->bHasEndedPlay)
		{
			Component->bHasEndedPlay = true;
			Component->EndPlay(Reason);
		}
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
	// Index loop: OnRegister may create another component (it is registered by CreateComponent).
	size_t Count = Components.size();
	for (size_t i = 0; i < Count && i < Components.size(); i++) RegisterComponent(Components[i].get());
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
	bBaseBeginPlayCalled = false;
	BeginPlay();
	if (!bBaseBeginPlayCalled)
	{
		LOG(LogActor, Error, "%s: BeginPlay override did not call AActor::BeginPlay", GetName().c_str());
		BeginPlayComponents();
	}
}

void AActor::DispatchEndPlay(EEndPlayReason Reason)
{
	if (!bHasBegunPlay || bEndPlayDispatched) return;
	bEndPlayDispatched = true;
	bBaseEndPlayCalled = false;
	EndPlay(Reason);
	if (!bBaseEndPlayCalled)
	{
		LOG(LogActor, Error, "%s: EndPlay override did not call AActor::EndPlay", GetName().c_str());
		EndPlayComponents(Reason);
	}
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
