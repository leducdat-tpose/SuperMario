#include "TimerManager.h"

#include <algorithm>

#include "Object.h"

void FTimerManager::SetTimer(FTimerHandle& Handle, FCallback Callback, float DelayMs, bool bLoop, const UObject* Owner)
{
	ClearTimer(Handle);
	Handle.Id = ++LastId;
	Timers.push_back({ Handle.Id, Owner, std::move(Callback), TimeMs + DelayMs, DelayMs, bLoop });
}

void FTimerManager::ClearTimer(FTimerHandle& Handle)
{
	if (!Handle.IsValid()) return;
	uint64_t Id = Handle.Id;
	Timers.erase(std::remove_if(Timers.begin(), Timers.end(), [Id](const FTimer& Timer) { return Timer.Id == Id; }), Timers.end());
	Handle.Invalidate();
}

void FTimerManager::ClearAllTimersForOwner(const UObject* Owner)
{
	if (Owner == nullptr) return;
	Timers.erase(std::remove_if(Timers.begin(), Timers.end(), [Owner](const FTimer& Timer) { return Timer.Owner == Owner; }), Timers.end());
}

const FTimerManager::FTimer* FTimerManager::Find(uint64_t Id) const
{
	for (const FTimer& Timer : Timers)
	{
		if (Timer.Id == Id) return &Timer;
	}
	return nullptr;
}

bool FTimerManager::IsTimerActive(const FTimerHandle& Handle) const
{
	return Handle.IsValid() && Find(Handle.Id) != nullptr;
}

float FTimerManager::GetTimerRemaining(const FTimerHandle& Handle) const
{
	const FTimer* Timer = Handle.IsValid() ? Find(Handle.Id) : nullptr;
	return Timer != nullptr ? (float)(Timer->FireTimeMs - TimeMs) : -1.0f;
}

void FTimerManager::Tick(float DeltaMs)
{
	TimeMs += DeltaMs;

	// Fire due timers in the order they were set. Callbacks may set or clear timers, so collect the
	// ids first and look each one up again before firing it.
	std::vector<uint64_t> Due;
	for (const FTimer& Timer : Timers)
	{
		if (Timer.FireTimeMs <= TimeMs) Due.push_back(Timer.Id);
	}

	for (uint64_t Id : Due)
	{
		auto It = std::find_if(Timers.begin(), Timers.end(), [Id](const FTimer& Timer) { return Timer.Id == Id; });
		if (It == Timers.end()) continue;	// cleared by an earlier callback
		// The owner was destroyed earlier in this pass (or step): never call into it.
		if (It->Owner != nullptr && It->Owner->IsPendingKill()) continue;
		FCallback Callback = It->Callback;
		if (It->bLoop) It->FireTimeMs += It->IntervalMs > 0.0 ? It->IntervalMs : DeltaMs;
		else Timers.erase(It);
		Callback();
	}
}
