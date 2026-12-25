#pragma once

#include <windows.h>

/*
	FGameClock - the single source of "now" for gameplay timers and animations.

	The game enables virtual time at start-up: the clock only moves when the main loop advances it by
	the (clamped) dt it gives to Update, so timers and motion stay in step, and scripted runs with a
	fixed dt are reproducible. Before EnableVirtualTime it falls back to the wall clock.
	Phase 1 of the refactor replaces this with world time.
*/
class FGameClock
{
public:
	// Virtual time starts high on purpose: timers use (ULONGLONG)-1 as "not started", and with the
	// wall clock (machine uptime) "now - start" is always large. Keep that behaviour in virtual mode.
	static constexpr ULONGLONG VirtualStartMs = 10000000ULL;

	static ULONGLONG NowMs()
	{
		return IsVirtualRef() ? VirtualNowRef() : GetTickCount64();
	}

	static void EnableVirtualTime()
	{
		IsVirtualRef() = true;
		VirtualNowRef() = VirtualStartMs;
	}

	static void Advance(DWORD Ms) { VirtualNowRef() += Ms; }

	static bool IsVirtual() { return IsVirtualRef(); }

private:
	// Function-local statics keep this header-only without C++17 inline variables.
	static bool& IsVirtualRef() { static bool bVirtual = false; return bVirtual; }
	static ULONGLONG& VirtualNowRef() { static ULONGLONG NowMs = 0; return NowMs; }
};
