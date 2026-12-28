#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define MUSHROOM_GRAVITY 0.002f
#define MUSHROOM_WALKING_SPEED 0.03f
#define MUSHROOM_BBOX_WIDTH 15
#define MUSHROOM_BBOX_HEIGHT 15
#define MUSHROOM_STATE_IDLE 100
#define MUSHROOM_STATE_WALKING 200
#define MUSHROOM_STATE_DIE 300

/*
	AMushroom - the super mushroom and the green (1-up) mushroom (moved from the legacy CMushroom,
	same behaviour and state-log values). Walks left with gravity, turns at walls, ignores other
	mushrooms. IPickup: the player grows (small -> big, 1000 points) or, in the tail form, gets a
	1-up effect.
*/
class AMushroom : public ABoxMoverActor, public IPickup
{
public:
	AMushroom();
	// Right after spawning (the legacy constructor).
	void Init(bool bInGreen);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	void SetState(int InState);

	// IPickup
	void OnPickedUp(IPlayer* Player, const FHitInfo& Hit) override;
	// The legacy OnCollisionWith.
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	int State = -1;
	bool bGreen = false;

	// What it looks like (Content/Flipbooks/Mushroom).
	class UFlipbookComponent* Sprite = nullptr;
};
