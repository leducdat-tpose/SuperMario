#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define COIN_GRAVITY	0.014f
#define TIME_FLY_UP		200
#define COIN_BBOX_WIDTH 10
#define COIN_BBOX_HEIGHT 16

/*
	ACoin - a coin (moved from the legacy CCoin, same behaviour and state-log values).

	Three kinds, chosen right after spawning (see FItemFactory and the scene loader):
	- placed in the level: stands still until the player picks it up;
	- popped out of a lucky box (InitFromLuckyBox): flies up for TIME_FLY_UP ms, falls back and
	  vanishes with a 100-point effect when it lands on a lucky box;
	- shown by a gold brick (SetOwnedByBrick): picking it up only hides it, the brick asks
	  IsCollected() and removes it (Destroy) when it turns back.
	IPickup is its player-facing role.
*/
class ACoin : public ABoxMoverActor, public IPickup
{
public:
	ACoin();

	void InitFromLuckyBox();
	void SetOwnedByBrick() { bOwnedByBrick = true; }
	bool IsCollected() const { return bCollected; }

	void Tick(float DeltaMs) override;
	void Render() const override;

	// IPickup
	void OnPickedUp(IPlayer* Player, const FHitInfo& Hit) override;

	// The legacy OnCollisionWith.
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	unsigned long long FlyStartMs = 0;
	bool bFlyingUp = false;
	bool bOwnedByBrick = false;
	bool bCollected = false;

	// What it looks like (Content/Flipbooks/Coin).
	class UFlipbookComponent* Sprite = nullptr;
};
