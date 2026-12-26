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
	void Render() const override;

	// ITrigger
	void OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit) override;

private:
	void Teleport(IPlayer* Player, float PlayerX, float PlayerY);
	UBoxComponent* Box = nullptr;
};
