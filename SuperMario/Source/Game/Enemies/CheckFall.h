#pragma once

#include "BoxMoverActor.h"
#include "EngineTypes.h"

#define CHECKFALL_GRAVITY 0.002f

/*
	ACheckFall - a small sensor box that an owner (a koopa, the hidden button) keeps beside or under
	itself to see whether the ground ends there: while enabled it falls with gravity and lands on
	blocking things, and the owner compares its height with its own (moved from the legacy
	CCheckFall, same behaviour and state-log values).

	It is its own actor (not a component of the owner): it has its own creation id, state-log line,
	tick range and place in the update order, as the legacy object had. Disabled, it neither ticks
	nor is a collision target (the legacy enable flag). Its vertical speed keeps growing while it is
	enabled and is never reset (legacy behaviour, visible in the state log).
	Its box is placed with a fractional half size (legacy float width), unlike the other actors.
*/
class ACheckFall : public ABoxMoverActor
{
public:
	ACheckFall();
	// Right after spawning: the box size (legacy constructor arguments), starting disabled.
	void Init(float Width, float Height);

	void SetEnabled(bool bInEnabled);
	bool IsEnabled() const { return bEnabled; }
	void SetX(float X);
	void SetY(float Y);
	float GetY() const { return GetActorLocation().Y; }

	void Tick(float DeltaMs) override;
	void Render() const override;
	bool IsDebugEnabled() const override { return bEnabled; }

	// The legacy OnNoCollision (vertical move only) and OnCollisionWith (coverage only).
	void OnNoCollision(float DeltaMs) override;
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	bool bEnabled = false;
};

// Spawns a check-fall sensor in the current play scene's world (nullptr if there is none).
FActorHandle SpawnCheckFall(float X, float Y, float Width, float Height);
