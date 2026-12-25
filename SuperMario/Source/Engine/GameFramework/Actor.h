#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "ActorComponent.h"

/*
	AActor - an object that lives in a UWorld (Unreal style).

	- Spawn with UWorld::SpawnActor<T>(); the world owns the actor. Spawning is deferred: the actor
	  enters the world (components registered, BeginPlay) at the next step boundary.
	- Destroy() only marks the actor; the world calls EndPlay and frees it at the end of the step,
	  so pointers stay valid for the rest of the step. Use FActorHandle for longer references.
	- The root component holds the actor's location; other scene components can attach to it.
*/
class AActor : public UObject
{
public:
	AActor();
	~AActor() override;

	UWorld* GetWorld() const override { return World; }

	// Lifecycle
	virtual void BeginPlay();
	virtual void EndPlay(EEndPlayReason Reason);
	virtual void Tick(float DeltaMs) {}
	// Draw the actor. Must not change gameplay state (it may run any number of times per step).
	virtual void Render() const {}

	void Destroy();
	bool IsPendingKill() const { return bPendingKill; }
	bool HasBegunPlay() const { return bHasBegunPlay; }
	FActorHandle GetHandle() const { return Handle; }

	// Location (of the root component)
	FVector2D GetActorLocation() const { return RootComponent->GetWorldLocation(); }
	void SetActorLocation(const FVector2D& Location) { RootComponent->SetWorldLocation(Location); }
	USceneComponent* GetRootComponent() const { return RootComponent; }

	// Components are owned by the actor. Call from the constructor (or before BeginPlay).
	template <typename T>
	T* CreateComponent(const std::string& ComponentName)
	{
		static_assert(std::is_base_of<UActorComponent, T>::value, "T must be a UActorComponent");
		std::unique_ptr<T> Component(new T());
		T* Raw = Component.get();
		Raw->SetName(ComponentName);
		Raw->Outer = this;
		Raw->Owner = this;
		Components.push_back(std::move(Component));
		if (bRegistered) RegisterComponent(Raw);
		return Raw;
	}

	template <typename T>
	T* FindComponent() const
	{
		for (const auto& Component : Components)
		{
			if (T* Typed = dynamic_cast<T*>(Component.get())) return Typed;
		}
		return nullptr;
	}

	const std::vector<std::unique_ptr<UActorComponent>>& GetComponents() const { return Components; }

	bool bCanEverTick = true;
	ETickGroup TickGroup = ETickGroup::PrePhysics;
	ERenderLayer RenderLayer = ERenderLayer::Items;

private:
	friend class UWorld;

	void RegisterAllComponents();
	void RegisterComponent(UActorComponent* Component);
	void DispatchBeginPlay();
	void DispatchEndPlay(EEndPlayReason Reason);
	void TickComponents(ETickGroup Group, float DeltaMs);

	UWorld* World = nullptr;
	FActorHandle Handle;
	USceneComponent* RootComponent = nullptr;
	std::vector<std::unique_ptr<UActorComponent>> Components;
	bool bRegistered = false;
	bool bHasBegunPlay = false;
	bool bPendingKill = false;
	bool bEndPlayDispatched = false;
};
