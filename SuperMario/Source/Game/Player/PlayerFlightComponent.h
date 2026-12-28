#pragma once

#include "ActorComponent.h"
#include "GameClock.h"

/*
	UPlayerFlightComponent - the tail form's flight (moved out of the player, same timing).

	Pressing Jump opens a short window (StartAllowWindow); once MARIO_ALLOW_FLY_TIME has passed the
	flight is allowed. Pressing Jump while running or in the air with the flight allowed starts a
	flight (Start) that lasts MARIO_FLY_COOLDOWN_TIME, so the player has to keep pressing Jump to
	stay up. Landing (Land) ends everything. The player owns the rules about who may fly (the tail
	form) and what flying does to gravity; this keeps the state and the timers.
*/
class UPlayerFlightComponent : public UActorComponent
{
public:
	bool IsFlying() const { return bFly; }
	bool IsAllowed() const { return bAllowFly; }
	// The flying animation (it stays after the flight ends, until landing).
	bool IsFlyAnimation() const { return bAniFly; }

	void StartAllowWindow() { AllowFlyStartMs = FGameClock::NowMs(); }
	// Allows the flight once the window has passed.
	void AllowIfReady();
	void Start();
	// During a flight: allows it once the window has passed, then ends it after the cooldown.
	// Returns true when the flight just ended.
	bool Update();
	void Land();
	void SetFlying(bool bInFly) { bFly = bInFly; }

private:
	bool bFly = false;
	bool bAllowFly = false;
	bool bAniFly = false;
	ULONGLONG AllowFlyStartMs = (ULONGLONG)-1;
	ULONGLONG FlyCooldownStartMs = 0;
};
