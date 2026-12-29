#include "World.h"

#include <algorithm>

#include "Log.h"
#include "BoxComponent.h"

UWorld::UWorld()
{
	SetName("World");
}

UWorld::~UWorld()
{
	TearDown();
}

void UWorld::AddPending(std::unique_ptr<AActor> Actor)
{
	// The slot (and so the handle) exists from the spawn on; the actor enters the world later.
	uint32_t Index;
	if (!FreeSlots.empty())
	{
		Index = FreeSlots.back();
		FreeSlots.pop_back();
	}
	else
	{
		Index = (uint32_t)Slots.size();
		Slots.push_back(FSlot());
	}
	Actor->Handle = FActorHandle{ Index, Slots[Index].Serial };
	Slots[Index].Actor = std::move(Actor);
	PendingSpawns.push_back(Index);
}

void UWorld::FlushPendingSpawns()
{
	// Take the list: BeginPlay may spawn more actors, which go to the next round of FlushPending.
	std::vector<uint32_t> Entering;
	Entering.swap(PendingSpawns);
	for (uint32_t Index : Entering)
	{
		AActor* Actor = Slots[Index].Actor.get();
		if (Actor == nullptr) continue;
		Order.push_back(Index);
		Actor->RegisterAllComponents();
		// An actor destroyed before it entered never begins play (it is freed by the destroy flush).
		if (!Actor->IsPendingKill()) Actor->DispatchBeginPlay();
	}
}

void UWorld::DestroyActor(AActor* Actor)
{
	if (Actor == nullptr || Actor->bPendingKill) return;
	Actor->bPendingKill = true;
	if (bTornDown) return;	// TearDown frees everything itself
	PendingDestroys.push_back(Actor);
}

void UWorld::FlushPendingDestroys()
{
	// Take the list: EndPlay may destroy more actors, which go to the next round of FlushPending.
	std::vector<AActor*> Destroying;
	Destroying.swap(PendingDestroys);
	for (AActor* Actor : Destroying)
	{
		Actor->DispatchEndPlay(EEndPlayReason::Destroyed);
	}
	for (AActor* Actor : Destroying) FreeActor(Actor);
}

void UWorld::FreeActor(AActor* Actor)
{
	TimerManager.ClearAllTimersForOwner(Actor);
	for (const auto& Component : Actor->Components) TimerManager.ClearAllTimersForOwner(Component.get());

	uint32_t Index = Actor->Handle.Index;
	Order.erase(std::remove(Order.begin(), Order.end(), Index), Order.end());
	PendingSpawns.erase(std::remove(PendingSpawns.begin(), PendingSpawns.end(), Index), PendingSpawns.end());
	Slots[Index].Serial++;	// every handle to this actor stops resolving
	Slots[Index].Actor.reset();
	FreeSlots.push_back(Index);
}

void UWorld::FlushPending()
{
	if (bTornDown) return;
	// Destroys first (a destroyed pending actor never begins play), then spawns; repeat while
	// EndPlay / BeginPlay keep producing more.
	for (int Round = 0; Round < 64 && (!PendingDestroys.empty() || !PendingSpawns.empty()); Round++)
	{
		FlushPendingDestroys();
		FlushPendingSpawns();
	}
	if (!PendingDestroys.empty() || !PendingSpawns.empty())
		LOG(LogWorld, Error, "FlushPending: actors keep spawning/destroying each other; continuing next step");
}

AActor* UWorld::Resolve(const FActorHandle& Handle) const
{
	if (!Handle.IsSet() || Handle.Index >= Slots.size()) return nullptr;
	const FSlot& Slot = Slots[Handle.Index];
	if (Slot.Serial != Handle.Serial || !Slot.Actor || Slot.Actor->IsPendingKill()) return nullptr;
	return Slot.Actor.get();
}

void UWorld::TickGroup(ETickGroup Group, float DeltaMs)
{
	// Spawns and destroys are deferred, so Order does not change during the loop; a copy keeps it
	// that way even if that rule is ever relaxed.
	std::vector<uint32_t> Snapshot = Order;
	for (uint32_t Index : Snapshot)
	{
		AActor* Actor = Slots[Index].Actor.get();
		if (Actor == nullptr || Actor->IsPendingKill() || !Actor->HasBegunPlay()) continue;
		if (!Actor->bAlwaysTick && TickFilter && !TickFilter(Actor)) continue;
		if (Actor->bCanEverTick && Actor->TickGroup == Group) Actor->Tick(DeltaMs);
		if (!Actor->IsPendingKill()) Actor->TickComponents(Group, DeltaMs);
	}
}

void UWorld::Tick(float DeltaMs)
{
	if (bTornDown) return;
	BeginStep(DeltaMs);
	TickGroup(ETickGroup::PrePhysics, DeltaMs);
	TickGroup(ETickGroup::DuringPhysics, DeltaMs);
	TickGroup(ETickGroup::PostPhysics, DeltaMs);
	EndStep();
}

void UWorld::BeginStep(float DeltaMs)
{
	if (bTornDown) return;
	FlushPending();
	EnteredThisStep.clear();
	TimerManager.Tick(DeltaMs);
}

bool UWorld::TickActor(AActor* Actor, float DeltaMs)
{
	if (bTornDown || Actor == nullptr || Actor->IsPendingKill() || !Actor->HasBegunPlay()) return false;
	if (!Actor->bAlwaysTick && TickFilter && !TickFilter(Actor)) return false;
	const ETickGroup Groups[] = { ETickGroup::PrePhysics, ETickGroup::DuringPhysics, ETickGroup::PostPhysics };
	for (ETickGroup Group : Groups)
	{
		if (Actor->IsPendingKill()) break;
		if (Actor->bCanEverTick && Actor->TickGroup == Group) Actor->Tick(DeltaMs);
		if (!Actor->IsPendingKill()) Actor->TickComponents(Group, DeltaMs);
	}
	return true;
}

void UWorld::EndStep() { FlushPending(); }

void UWorld::EnterPendingSpawns(std::vector<AActor*>* OutEntered)
{
	if (bTornDown) return;
	size_t First = Order.size();
	for (int Round = 0; Round < 64 && !PendingSpawns.empty(); Round++) FlushPendingSpawns();
	for (size_t i = First; i < Order.size(); i++)
	{
		EnteredThisStep.push_back(Order[i]);
		AActor* Actor = Slots[Order[i]].Actor.get();
		if (OutEntered != nullptr && Actor != nullptr && Actor->HasBegunPlay()) OutEntered->push_back(Actor);
	}
}

void UWorld::Render() const
{
	std::vector<const AActor*> Sorted;
	Sorted.reserve(Order.size());
	ForEachActor([&Sorted](const AActor* Actor) { Sorted.push_back(Actor); });
	// stable_sort keeps spawn order inside a layer.
	std::stable_sort(Sorted.begin(), Sorted.end(),
		[](const AActor* A, const AActor* B) { return (int)A->RenderLayer < (int)B->RenderLayer; });
	for (const AActor* Actor : Sorted) Actor->Render();
}

void UWorld::TearDown()
{
	if (bTornDown) return;
	bTornDown = true;
	GameMode = nullptr;	// freed with the other actors below
	GameState = nullptr;
	for (uint32_t Index : Order)
	{
		AActor* Actor = Slots[Index].Actor.get();
		if (Actor != nullptr) Actor->DispatchEndPlay(EEndPlayReason::WorldTornDown);
	}
	Order.clear();
	PendingSpawns.clear();
	PendingDestroys.clear();
	TimerManager.ClearAll();	// their owners are about to be freed
	Slots.clear();
	FreeSlots.clear();
}

bool UWorld::IsCollisionTarget(const AActor* Actor) const
{
	if (Actor == nullptr || Actor->IsPendingKill() || !Actor->HasBegunPlay()) return false;
	return std::find(EnteredThisStep.begin(), EnteredThisStep.end(), Actor->GetHandle().Index) == EnteredThisStep.end();
}

void UWorld::StepInOrder(float DeltaMs)
{
	if (bTornDown) return;
	BeginStep(DeltaMs);
	// Actors are not freed during the loop (only at the step boundaries), so the pointers stay valid.
	OrderedStepActors.clear();
	ForEachActor([this](AActor* Actor) { if (Actor->HasBegunPlay()) OrderedStepActors.push_back(Actor); });
	std::stable_sort(OrderedStepActors.begin(), OrderedStepActors.end(), AActor::OrderLess);
	bInOrderedStep = true;
	for (size_t Next = 0; ; Next++)
	{
		// Actors spawned during the loop enter now and update in this loop.
		EnterPendingSpawns(&OrderedStepActors);
		if (Next >= OrderedStepActors.size()) break;
		TickActor(OrderedStepActors[Next], DeltaMs);	// skips pending-kill and filtered-out actors
	}
	bInOrderedStep = false;
	OrderedStepActors.clear();
	EndStep();
}

void UWorld::RenderInOrder() const
{
	std::vector<const AActor*> Actors;
	std::vector<const AActor*> Overlays;
	ForEachActor([&](const AActor* Actor)
	{
		(Actor->RenderLayer >= ERenderLayer::Effects ? Overlays : Actors).push_back(Actor);
	});
	std::stable_sort(Actors.begin(), Actors.end(), AActor::OrderLess);
	for (const AActor* Actor : Actors) Actor->Render();
	std::stable_sort(Overlays.begin(), Overlays.end(),
		[](const AActor* A, const AActor* B) { return A->RenderLayer < B->RenderLayer; });
	for (const AActor* Actor : Overlays) Actor->Render();
}

void UWorld::GatherColliders(std::vector<ICollider*>& Out) const
{
	if (ColliderGatherer) { ColliderGatherer(Out); return; }
	if (bOrderByKey)
	{
		// During an ordered step the step's list is already sorted (actors entering mid-step are
		// appended and are not targets); outside it, sort now.
		std::vector<AActor*> Sorted;
		if (!bInOrderedStep)
		{
			ForEachActor([&Sorted](AActor* Actor) { Sorted.push_back(Actor); });
			std::stable_sort(Sorted.begin(), Sorted.end(), AActor::OrderLess);
		}
		for (AActor* Actor : bInOrderedStep ? OrderedStepActors : Sorted)
		{
			if (!IsCollisionTarget(Actor)) continue;
			for (const auto& Component : Actor->GetComponents())
			{
				UBoxComponent* Box = dynamic_cast<UBoxComponent*>(Component.get());
				if (Box != nullptr && Box->IsColliderActive()) Out.push_back(Box);
			}
		}
		return;
	}
	ForEachActor([this, &Out](AActor* Actor)
	{
		if (!IsCollisionTarget(Actor)) return;
		for (const auto& Component : Actor->GetComponents())
		{
			if (UBoxComponent* Box = dynamic_cast<UBoxComponent*>(Component.get()))
			{
				if (Box->IsColliderActive()) Out.push_back(Box);
			}
		}
	});
}

size_t UWorld::GetActorCount() const
{
	size_t Count = 0;
	ForEachActor([&Count](const AActor*) { Count++; });
	return Count;
}
