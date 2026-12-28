#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "ActorComponent.h"
#include "DebugIds.h"

/*
	AActor - an object that lives in a UWorld (Unreal style).

	- Spawn with UWorld::SpawnActor<T>(); the world owns the actor. The actor has a valid handle at
	  once, but enters the world (components registered, BeginPlay, ticking) at the next step boundary.
	- Destroy() only marks the actor; the world calls EndPlay and frees it at the next step boundary,
	  never while a caller may still be using it. Use FActorHandle for references kept across steps.
	- Overrides of BeginPlay/EndPlay should call the base version (Super); if they forget, the world
	  still begins/ends the components and logs an error.
	- The root component holds the actor's location; other scene components can attach to it.
*/
class AActor : public UObject
{
public:
	AActor();
	~AActor() override;
	// For infrastructure actors (controllers): no debug id (0), so they do not shift the ids of the
	// gameplay objects; state logs and test lookups skip actors with id 0.
	enum class ENoDebugId { Tag };
	explicit AActor(ENoDebugId);

	UWorld* GetWorld() const override { return World; }
	bool IsPendingKill() const override { return bPendingKill; }

	// Lifecycle
	virtual void BeginPlay();
	virtual void EndPlay(EEndPlayReason Reason);
	virtual void Tick(float DeltaMs) {}
	// Draw the actor. Must not change gameplay state (it may run any number of times per step).
	virtual void Render() const {}

	// For state logs and debugging: a state code and velocity (a migrated legacy class reports the
	// same values its legacy version did, so regression logs stay comparable).
	virtual int GetDebugState() const { return -1; }
	// Stable identity for logs: creation order (FDebugIds); 0 for controllers.
	virtual int GetDebugId() const { return DebugId; }
	// False for infrastructure actors (controllers, game mode: id 0); logs, test lookups and the
	// debug overlay list only gameplay objects.
	bool IsGameplayObject() const { return DebugId != 0; }
	// Place in the update, collision target and draw order (see FDebugIds): by default its creation
	// id. An actor that must come later than it was created (the koopa, after its checkfall helper)
	// sets FDebugIds::OrderKeyAfterLastId() at the right moment.
	int GetOrderKey() const { return OrderKeyOverride != 0 ? OrderKeyOverride : FDebugIds::ActorOrderKey(DebugId); }
	void SetOrderKey(int Key) { OrderKeyOverride = Key; }
	// The order of update, collision targets and drawing: by order key, ties by creation id.
	static bool OrderLess(const AActor* A, const AActor* B)
	{
		if (A->GetOrderKey() != B->GetOrderKey()) return A->GetOrderKey() < B->GetOrderKey();
		return A->GetDebugId() < B->GetDebugId();
	}
	virtual FVector2D GetDebugVelocity() const { return FVector2D(); }
	// The legacy enable flag a migrated class reports in state logs.
	virtual bool IsDebugEnabled() const { return true; }
	// Test setup (automation "place"): sets the velocity GetDebugVelocity reports.
	virtual void SetDebugVelocity(const FVector2D& Velocity) {}

	void Destroy();
	bool HasBegunPlay() const { return bHasBegunPlay; }
	// True once the actor entered the world (it ticks from then on until destroyed).
	bool HasEnteredWorld() const { return bRegistered; }
	FActorHandle GetHandle() const { return Handle; }

	// Location (of the root component)
	FVector2D GetActorLocation() const { return RootComponent->GetWorldLocation(); }
	void SetActorLocation(const FVector2D& Location) { RootComponent->SetWorldLocation(Location); }
	USceneComponent* GetRootComponent() const { return RootComponent; }

	// Components are owned by the actor. Usually created in the constructor; created later, they are
	// registered (and begin play) at once.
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
		for (size_t i = 0; i < Components.size(); i++)
		{
			if (T* Typed = dynamic_cast<T*>(Components[i].get())) return Typed;
		}
		return nullptr;
	}

	const std::vector<std::unique_ptr<UActorComponent>>& GetComponents() const { return Components; }

	bool bCanEverTick = true;
	// Tick even when the world's tick filter (the legacy 300 px update range) would skip the actor.
	bool bAlwaysTick = false;
	ETickGroup TickGroup = ETickGroup::PrePhysics;
	ERenderLayer RenderLayer = ERenderLayer::Items;

private:
	friend class UWorld;

	void RegisterAllComponents();
	void RegisterComponent(UActorComponent* Component);
	void BeginPlayComponents();
	void EndPlayComponents(EEndPlayReason Reason);
	void DispatchBeginPlay();
	void DispatchEndPlay(EEndPlayReason Reason);
	void TickComponents(ETickGroup Group, float DeltaMs);

	UWorld* World = nullptr;
	FActorHandle Handle;
	int DebugId = 0;
	int OrderKeyOverride = 0;
	USceneComponent* RootComponent = nullptr;
	std::vector<std::unique_ptr<UActorComponent>> Components;
	bool bRegistered = false;
	bool bHasBegunPlay = false;
	bool bPendingKill = false;
	bool bEndPlayDispatched = false;
	bool bBaseBeginPlayCalled = false;
	bool bBaseEndPlayCalled = false;
};
