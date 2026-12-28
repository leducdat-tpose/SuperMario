#pragma once

#include "Actor.h"
#include "GameplayInterfaces.h"

class UBoxComponent;

#define TELEPORT_BBOX_WIDTH 32
#define TELEPORT_BBOX_HEIGHT 16

/*
	ATeleport - a pipe mouth that takes the player into or out of the secret room (moved from the
	legacy CTeleport): sitting on it goes down, touching it from the secret room comes back. ITrigger.
*/
class ATeleport : public AActor, public ITrigger
{
public:
	ATeleport();
	// The pipe's destination: a player touching it while inside the window (strictly between
	// Left/Right and Top/Bottom) is moved to (ToX, ToY). Without a destination it does nothing.
	void SetDestination(const FBox2D& InWindow, const FVector2D& InTo) { Window = InWindow; To = InTo; bHasDestination = true; }
	void Render() const override;

	// ITrigger
	void OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit) override;

private:
	void Teleport(IPlayer* Player, float PlayerX, float PlayerY);
	UBoxComponent* Box = nullptr;
	bool bHasDestination = false;
	FBox2D Window;
	FVector2D To;
};
