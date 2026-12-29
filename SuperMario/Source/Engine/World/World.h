#pragma once

#include <memory>
#include <type_traits>
#include <vector>

#include "Actor.h"
#include "GameModeBase.h"
#include "GameStateBase.h"
#include <functional>

#include "TimerManager.h"
#include "CollisionSystem.h"

/*
	UWorld - owns the actors of one scene, their timers and the order they tick and draw in.

	One step (Tick):
		1. boundary: destroyed actors get EndPlay and are freed; spawned actors enter the world
		   (components registered, BeginPlay) - repeated until nothing is pending
		2. timers advance and fire
		3. actors and their components tick by group: PrePhysics, DuringPhysics, PostPhysics
		4. boundary again (actors spawned or destroyed during the step)
	Spawning and destroying are never immediate: a pointer stays valid until the next boundary, so
	callers (including the legacy scene code, which runs before the world tick) can keep using it.

	Rule: actor and component destructors must not use the world (no Resolve, Destroy, SpawnActor or
	timers): during TearDown the world is half freed. Clean-up that needs the world goes in EndPlay.
	Render draws actors sorted by (RenderLayer, spawn order).

	ULevel owns the world and ticks its actors one by one in order-key order (TickActor).
*/
class UWorld : public UObject
{
public:
	// The rules of this world (set by the host when it creates the world; owned by the world as an
	// actor like any other).
	AGameModeBase* GetAuthGameMode() const { return GameMode; }
	void SetGameMode(AGameModeBase* InGameMode) { GameMode = InGameMode; }
	template <typename T> T* GetAuthGameModeAs() const { return dynamic_cast<T*>(GameMode); }
	// The level's state (AGameStateBase); the world owns it like any actor.
	AGameStateBase* GetGameState() const { return GameState; }
	void SetGameState(AGameStateBase* InGameState) { GameState = InGameState; }
	template <typename T> T* GetGameStateAs() const { return dynamic_cast<T*>(GameState); }

	UWorld();
	~UWorld() override;

	UWorld* GetWorld() const override { return const_cast<UWorld*>(this); }

	// Spawn an actor. It is owned by the world and has a valid handle at once; it enters the world
	// (BeginPlay runs) at the next step boundary, so spawning from anywhere is safe.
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

	// Marks the actor; EndPlay and freeing happen at the next step boundary.
	void DestroyActor(AActor* Actor);

	// nullptr once the actor was destroyed (or the handle was never set). Like Unreal, it also
	// resolves actors that were spawned but have not entered the world yet (no BeginPlay yet: check
	// HasBegunPlay() when that matters).
	AActor* Resolve(const FActorHandle& Handle) const;
	template <typename T>
	T* ResolveAs(const FActorHandle& Handle) const { return dynamic_cast<T*>(Resolve(Handle)); }

	// One step: BeginStep, every actor's tick by tick group, EndStep.
	void Tick(float DeltaMs);
	void Render() const;

	// The same step in pieces, for a host that ticks actors interleaved with its own objects (the play
	// scene ticks each actor where the legacy update loop would have updated it):
	// BeginStep (step boundary + timers), TickActor for each actor, EndStep (step boundary).
	// Rules of a step, both ways:
	// - Timers fire at the start of the step, before any actor ticks.
	// - Tick groups order the groups globally in Tick (every actor's PrePhysics, then every
	//   DuringPhysics, ...) but only within one actor in TickActor (its own PrePhysics, then its
	//   DuringPhysics, ...). Work that must see every actor moved (camera, followers) runs after
	//   the step, not in PostPhysics.
	// - Actors that enter during the step (EnterPendingSpawns) tick in it but are not collision
	//   targets (GatherColliders) until the next step.
	void BeginStep(float DeltaMs);
	// Ticks one actor, all its tick groups in order (skipped when not begun, pending kill or filtered
	// out). Returns whether it ticked.
	bool TickActor(AActor* Actor, float DeltaMs);
	void EndStep();
	// Lets actors spawned during the step enter now (BeginPlay), so a host that ticks actors one by
	// one (TickActor) can tick them in the same step. Never call it while
	// the world itself is iterating (from inside TickActor).
	// Appends the actors that entered (began play) to OutEntered, if given, in entry order.
	void EnterPendingSpawns(std::vector<AActor*>* OutEntered = nullptr);

	// Runs a step boundary without ticking: pending destroys and spawns take effect. For tests and
	// for code that needs spawned actors to have begun play before the next step.
	void FlushPending();

	// Ends play for every actor and frees them (scene unload).
	void TearDown();

	// Order by key (AActor::OrderLess) instead of spawn order: StepInOrder, RenderInOrder and
	// GatherColliders then all follow the actors' order keys (the play levels use it).
	bool bOrderByKey = false;
	// One step, actors ticked one by one in order-key order (BeginStep, TickActor, EndStep); actors
	// spawned during the step enter at once and tick in it (appended: their keys are larger).
	void StepInOrder(float DeltaMs);
	bool IsInOrderedStep() const { return bInOrderedStep; }
	// Draws the gameplay actors (layers below Effects) by order key, then the others (debug, HUD)
	// by layer.
	void RenderInOrder() const;

	// Colliders for FCollisionSystem this step: every active UBoxComponent of the actors that are
	// collision targets, in spawn order or (bOrderByKey) order-key order, unless a gatherer is set.
	void GatherColliders(std::vector<ICollider*>& Out) const;
	using FColliderSource = std::function<void(std::vector<ICollider*>&)>;
	// Replaces GatherColliders, for a host that needs its own target order (the play scene sorts by
	// order key). It should use IsCollisionTarget for the actors.
	void SetColliderGatherer(FColliderSource Gatherer) { ColliderGatherer = std::move(Gatherer); }
	// Whether an actor's boxes are collision targets now: begun play, not pending kill, and not
	// entered during the current step.
	bool IsCollisionTarget(const AActor* Actor) const;

	// Optional rule deciding whether an actor ticks this step (its components too). The play scene
	// sets the legacy rule "only within 300 px of the player" so a class moved to an actor keeps the
	// timing it had. Actors with bAlwaysTick ignore it.
	using FTickFilter = std::function<bool(const AActor*)>;
	void SetTickFilter(FTickFilter Filter) { TickFilter = std::move(Filter); }

	FTimerManager& GetTimerManager() { return TimerManager; }
	double GetTimeMs() const { return TimerManager.GetTimeMs(); }

	// Actors that entered the world and are not pending kill, in spawn order.
	size_t GetActorCount() const;
	template <typename Fn>
	void ForEachActor(Fn&& Function) const
	{
		// Copy: the callback may destroy actors (deferred) or spawn new ones (deferred).
		std::vector<uint32_t> Snapshot = Order;
		for (uint32_t Index : Snapshot)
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
	// Actors that entered during the current step (EnterPendingSpawns): not collision targets yet.
	std::vector<uint32_t> EnteredThisStep;
	FColliderSource ColliderGatherer;
	bool bInOrderedStep = false;
	std::vector<AActor*> OrderedStepActors;	// the step's actors in order, while bInOrderedStep
	void FlushPendingDestroys();
	void FreeActor(AActor* Actor);
	void TickGroup(ETickGroup Group, float DeltaMs);

	AGameModeBase* GameMode = nullptr;
	AGameStateBase* GameState = nullptr;
	std::vector<FSlot> Slots;
	std::vector<uint32_t> FreeSlots;
	std::vector<uint32_t> Order;	// slot indices of actors in the world, in spawn order
	std::vector<uint32_t> PendingSpawns;	// slot indices waiting to enter the world
	std::vector<AActor*> PendingDestroys;
	FTimerManager TimerManager;
	FTickFilter TickFilter;
	bool bTornDown = false;
};
