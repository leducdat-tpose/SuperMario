#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define RANDOMGADGET_GRAVITY -0.00017f
#define RANDOMGADGET_EXIST_TIME 3200
#define RANDOMGADGET_BBOX_WIDTH 16
#define RANDOMGADGET_BBOX_HEIGHT 16
#define ID_ANI_RANDOMGADGET 21000
#define ID_ANI_MUSHROOM_GADGET 21010
#define ID_ANI_FLOWER_GADGET 21020
#define ID_ANI_STAR_GADGET 21030

/*
	ARandomGadget - the roulette card at the end of the level (moved from the legacy CRandomGadget,
	same behaviour and state-log values). Picking it up (IPickup) draws a card (mushroom, flower, star;
	seeded from the game clock), finishes the level and floats the card up for
	RANDOMGADGET_EXIST_TIME ms. It moves vertically without scanning (legacy IsCollidable 0).
*/
class ARandomGadget : public ABoxMoverActor, public IPickup
{
public:
	ARandomGadget();

	void Tick(float DeltaMs) override;
	void Render() const override;

	// IPickup
	void OnPickedUp(IPlayer* Player, const FHitInfo& Hit) override;
	// The legacy OnCollisionWith (empty) and OnNoCollision (vertical).
	void OnCollisionHit(const FHitResult& Hit) override {}
	void OnNoCollision(float DeltaMs) override;

private:
	void CollectGadget();

	int Collected = 0;	// 0, or the card (10, 20, 30)
	unsigned long long DeleteStartMs = (unsigned long long)-1;
};
