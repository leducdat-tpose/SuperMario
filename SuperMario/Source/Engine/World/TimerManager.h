#pragma once

#include <cstdint>
#include <functional>
#include <vector>

/*
	FTimerManager - timers in world time (Unreal style). Owned by UWorld and advanced by its Tick,
	so timers stop while the world does not tick (pause).

		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, [this]() { ... }, 600.0f, false);
		World->GetTimerManager().ClearTimer(Handle);

	A timer whose callback belongs to an object must be cleared in that object's EndPlay (or pass
	the object as Owner and call ClearAllTimersForOwner).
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
	void SetTimer(FTimerHandle& Handle, FCallback Callback, float DelayMs, bool bLoop = false, const void* Owner = nullptr);
	void ClearTimer(FTimerHandle& Handle);
	void ClearAllTimersForOwner(const void* Owner);

	bool IsTimerActive(const FTimerHandle& Handle) const;
	// Milliseconds until the timer fires, or -1 when it is not active.
	float GetTimerRemaining(const FTimerHandle& Handle) const;

	void Tick(float DeltaMs);
	float GetTimeMs() const { return TimeMs; }

private:
	struct FTimer
	{
		uint64_t Id;
		const void* Owner;
		FCallback Callback;
		float FireTimeMs;
		float IntervalMs;
		bool bLoop;
	};

	const FTimer* Find(uint64_t Id) const;

	std::vector<FTimer> Timers;
	uint64_t LastId = 0;
	float TimeMs = 0.0f;
};
