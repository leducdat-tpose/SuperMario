#pragma once

#include "BoxMoverActor.h"
#include "EngineTypes.h"
#include "GameplayInterfaces.h"

#define BRICK_WIDTH 16
#define BRICK_BBOX_WIDTH 16
#define BRICK_BBOX_HEIGHT 16
#define BRICK_CHANGE_TO_COIN_TIME 10000
#define TYPE_NORMAL_BRICK 0
#define TYPE_GOLD_BRICK 100

/*
	ABrick - a brick block (moved from the legacy CBrick, same behaviour and state-log values).
	Blocking. A gold brick breaks under the tail or a sliding shell (hit from the side), and turns into
	a coin for BRICK_CHANGE_TO_COIN_TIME ms once the hidden button is pressed (no collision of its
	own meanwhile; if the coin was taken, the brick is gone when it turns back).
*/
class ABrick : public ABoxMoverActor, public IDamageable
{
public:
	ABrick();
	// Right after spawning (the legacy constructor).
	void Init(int InType);

	void Tick(float DeltaMs) override;
	void Render() const override;

	int GetType() const { return Type; }

	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;
	// The legacy OnCollisionWith / OnNoCollision (nothing; it does not scan and never moves).
	void OnCollisionHit(const FHitResult& Hit) override {}
	void OnNoCollision(float DeltaMs) override {}

private:
	void ChangeToCoin();
	void ChangeBackToBrick();
	void SetChangedToCoin(bool bInChanged);

	int Type = TYPE_NORMAL_BRICK;
	bool bChangedToCoin = false;
	unsigned long long ChangeToCoinStartMs = (unsigned long long)-1;
	FActorHandle Coin;	// the ACoin shown while changed to a coin

	// What it looks like (Content/Flipbooks/Brick).
	class UFlipbookComponent* Sprite = nullptr;
};
