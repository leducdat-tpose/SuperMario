#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "Actor.h"
#include "TimerManager.h"

/*
	UWorld - owns the actors of one scene, their timers and the order they tick and draw in.

	One step (Tick):
		1. actors spawned since the last step enter the world: components registered, BeginPlay
		2. timers advance and fire
		3. actors and their components tick by group: PrePhysics, DuringPhysics, PostPhysics
		4. actors destroyed during the step get EndPlay and are freed; actors spawned during the step
		   enter the world (they tick from the next step)
	Render draws actors sorted by (RenderLayer, spawn order).

	During the move from the legacy scene code, CPlayScene keeps its own object list and owns a
	UWorld for new actors; both are updated every step (legacy first).
*/
class UWorld : public UObject
{
public:
	UWorld();
	~UWorld() override;

	UWorld* GetWorld() const override { return const_cast<UWorld*>(this); }

	// Spawn an actor. It is owned by the world and enters it at the next step boundary (BeginPlay
	// runs then), so spawning while the world ticks is safe.
	template <typename T>
	T* SpawnActor(const FVector2D& Location = FVector2D())
	{
		static_assert(std::is_base_of<AActor, T>::value, "T must be an AActor");
		std::unique_ptr<T> Actor(new T());
		T* Raw = Actor.get();
		Raw->World = this;
		Raw->Outer = this;
		Raw->SetActorLocation(Location);
		AddPending(std::move(Actor));
		return Raw;
	}

	// Marks the actor; EndPlay and freeing happen at the end of the current step.
	void DestroyActor(AActor* Actor);

	// nullptr once the actor was destroyed (or the handle was never set).
	AActor* Resolve(const FActorHandle& Handle) const;
	template <typename T>
	T* ResolveAs(const FActorHandle& Handle) const { return dynamic_cast<T*>(Resolve(Handle)); }

	void Tick(float DeltaMs);
	void Render() const;

	// Ends play for every actor and frees them (scene unload).
	void TearDown();

	FTimerManager& GetTimerManager() { return TimerManager; }
	float GetTimeMs() const { return TimerManager.GetTimeMs(); }

	// Actors in the world (spawned ones not yet entered are not included), in spawn order.
	size_t GetActorCount() const;
	template <typename Fn>
	void ForEachActor(Fn&& Function) const
	{
		for (uint32_t Index : Order)
		{
			const FSlot& Slot = Slots[Index];
			if (Slot.Actor && !Slot.Actor->IsPendingKill()) Function(Slot.Actor.get());
		}
	}

private:
	struct FSlot
	{
		std::unique_ptr<AActor> Actor;
		uint32_t Serial = 1;
	};

	void AddPending(std::unique_ptr<AActor> Actor);
	void FlushPendingSpawns();
	void FlushPendingDestroys();
	void TickGroup(ETickGroup Group, float DeltaMs);

	std::vector<FSlot> Slots;
	std::vector<uint32_t> FreeSlots;
	std::vector<uint32_t> Order;	// slot indices in spawn order
	std::vector<std::unique_ptr<AActor>> PendingSpawns;
	std::vector<AActor*> PendingDestroys;
	FTimerManager TimerManager;
	bool bTicking = false;
	bool bTornDown = false;
};
