#pragma once

#include <cstdint>
#include <functional>
#include <vector>

class UObject;

/*
	FTimerManager - timers in world time (Unreal style). Owned by UWorld and advanced by its Tick,
	so timers stop while the world does not tick (pause).

		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, [this]() { ... }, 600.0f, false);
		World->GetTimerManager().ClearTimer(Handle);

	A callback that uses an object must pass that object as Owner: the timer is skipped once the owner
	is pending kill and removed when its actor is destroyed (UWorld clears the actor's and its
	components' timers). Callbacks without an owner must not capture objects that can go away.
*/
struct FTimerHandle
{
	uint64_t Id = 0;
	bool IsValid() const { return Id != 0; }
	void Invalidate() { Id = 0; }
};

class FTimerManager
{
public:
	using FCallback = std::function<void()>;

	// Calls Callback after DelayMs of world time (then every DelayMs when bLoop). Replaces a timer
	// already running on Handle.
	void SetTimer(FTimerHandle& Handle, FCallback Callback, float DelayMs, bool bLoop = false, const UObject* Owner = nullptr);
	void ClearTimer(FTimerHandle& Handle);
	void ClearAllTimersForOwner(const UObject* Owner);
	void ClearAll() { Timers.clear(); }

	bool IsTimerActive(const FTimerHandle& Handle) const;
	// Milliseconds until the timer fires, or -1 when it is not active.
	float GetTimerRemaining(const FTimerHandle& Handle) const;

	void Tick(float DeltaMs);
	double GetTimeMs() const { return TimeMs; }

private:
	struct FTimer
	{
		uint64_t Id;
		const UObject* Owner;
		FCallback Callback;
		double FireTimeMs;
		double IntervalMs;
		bool bLoop;
	};

	const FTimer* Find(uint64_t Id) const;

	std::vector<FTimer> Timers;
	uint64_t LastId = 0;
	double TimeMs = 0.0;	// double: float would lose millisecond precision after a few hours
};
