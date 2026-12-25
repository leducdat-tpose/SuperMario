#include "World.h"

#include <algorithm>

#include "Log.h"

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
	PendingSpawns.push_back(std::move(Actor));
}

void UWorld::FlushPendingSpawns()
{
	// BeginPlay may spawn more actors; they are appended and entered in the same loop.
	for (size_t i = 0; i < PendingSpawns.size(); i++)
	{
		std::unique_ptr<AActor> Actor = std::move(PendingSpawns[i]);
		AActor* Raw = Actor.get();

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
		Slots[Index].Actor = std::move(Actor);
		Raw->Handle = FActorHandle{ Index, Slots[Index].Serial };
		Order.push_back(Index);

		Raw->RegisterAllComponents();
		// An actor destroyed before it entered the world never begins play.
		if (!Raw->IsPendingKill()) Raw->DispatchBeginPlay();
	}
	PendingSpawns.clear();
}

void UWorld::DestroyActor(AActor* Actor)
{
	if (Actor == nullptr || Actor->bPendingKill) return;
	Actor->bPendingKill = true;
	if (bTornDown) return;	// TearDown frees everything itself
	PendingDestroys.push_back(Actor);
	// Outside a step (e.g. from a test or the scene code), destroy right away.
	if (!bTicking) FlushPendingDestroys();
}

void UWorld::FlushPendingDestroys()
{
	// EndPlay may destroy more actors; they are appended and handled in the same loop.
	for (size_t i = 0; i < PendingDestroys.size(); i++)
	{
		AActor* Actor = PendingDestroys[i];
		Actor->DispatchEndPlay(EEndPlayReason::Destroyed);
		TimerManager.ClearAllTimersForOwner(Actor);

		if (!Actor->Handle.IsSet())
		{
			// Still waiting to enter the world: drop it from the pending list.
			auto It = std::find_if(PendingSpawns.begin(), PendingSpawns.end(),
				[Actor](const std::unique_ptr<AActor>& Pending) { return Pending.get() == Actor; });
			if (It != PendingSpawns.end()) PendingSpawns.erase(It);
			continue;
		}

		uint32_t Index = Actor->Handle.Index;
		Order.erase(std::remove(Order.begin(), Order.end(), Index), Order.end());
		Slots[Index].Serial++;	// every handle to this actor stops resolving
		Slots[Index].Actor.reset();
		FreeSlots.push_back(Index);
	}
	PendingDestroys.clear();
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
	// Spawns are deferred, but actors may be marked pending kill while we iterate; use a copy of
	// the indices so the loop never depends on Order staying unchanged.
	std::vector<uint32_t> Snapshot = Order;
	for (uint32_t Index : Snapshot)
	{
		AActor* Actor = Slots[Index].Actor.get();
		if (Actor == nullptr || Actor->IsPendingKill() || !Actor->HasBegunPlay()) continue;
		if (Actor->bCanEverTick && Actor->TickGroup == Group) Actor->Tick(DeltaMs);
		if (!Actor->IsPendingKill()) Actor->TickComponents(Group, DeltaMs);
	}
}

void UWorld::Tick(float DeltaMs)
{
	if (bTornDown) return;
	FlushPendingSpawns();

	bTicking = true;
	TimerManager.Tick(DeltaMs);
	TickGroup(ETickGroup::PrePhysics, DeltaMs);
	TickGroup(ETickGroup::DuringPhysics, DeltaMs);
	TickGroup(ETickGroup::PostPhysics, DeltaMs);
	bTicking = false;

	FlushPendingDestroys();
	FlushPendingSpawns();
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
	for (uint32_t Index : Order)
	{
		AActor* Actor = Slots[Index].Actor.get();
		if (Actor != nullptr) Actor->DispatchEndPlay(EEndPlayReason::WorldTornDown);
	}
	Order.clear();
	Slots.clear();
	FreeSlots.clear();
	PendingSpawns.clear();
	PendingDestroys.clear();
}

size_t UWorld::GetActorCount() const
{
	size_t Count = 0;
	ForEachActor([&Count](const AActor*) { Count++; });
	return Count;
}
