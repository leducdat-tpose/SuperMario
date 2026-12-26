#pragma once

#include "BoxMoverActor.h"

/*
	AHitBox - the tail form's swing (moved from the legacy CHitBox, same behaviour and state-log
	values). The player creates one when it takes the tail form (a new one each time; older ones stay
	disabled), and enables it at its side, flying forward, for each swing. Enabled, it moves by its
	velocity, damages what it touches (FDamageEvent Tail) and disables itself on any hit; the other
	hits of that step are still delivered, as in the legacy code (Process checks the source only
	before it starts). Disabled, it neither ticks nor is a collision target.
*/
class AHitBox : public ABoxMoverActor
{
public:
	AHitBox();

	void SetEnabled(bool bInEnabled);
	bool IsEnabled() const { return bEnabled; }
	// The swing: position, facing and speed (the legacy SetPosition / SetDirection / SetSpeed).
	void Launch(const FVector2D& Location, int InDirection, const FVector2D& InVelocity);

	void Tick(float DeltaMs) override;
	void Render() const override;
	bool IsDebugEnabled() const override { return bEnabled; }

	bool IsSourceActive() const override { return bEnabled && !IsPendingKill(); }
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	bool bEnabled = false;
	int Direction = 1;	// legacy nx
};

// Spawns a disabled hit box in the current play scene's world.
FActorHandle SpawnHitBox(float X, float Y);
