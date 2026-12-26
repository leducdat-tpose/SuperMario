#pragma once

#include "Actor.h"
#include "GameplayInterfaces.h"

class UBoxComponent;

/*
	APortal - the area at the end of the level that sends the player back to the world map once the
	level is finished (moved from the legacy CPortal). ITrigger. Its box is centred with float
	half sizes, as the legacy box was; drawn as that box.
*/
class APortal : public AActor, public ITrigger
{
public:
	APortal();
	// Right after spawning: the size (legacy right - left, bottom - top).
	void Init(float Width, float Height);
	void Render() const override;

	// ITrigger
	void OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit) override;

private:
	UBoxComponent* Box = nullptr;
};
