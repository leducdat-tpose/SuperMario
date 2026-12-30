#pragma once

#include "GameplayActor.h"
#include "GameplayInterfaces.h"

#define HOPPER_GRAVITY 0.002f
#define HOPPER_JUMP_SPEED 0.42f
#define HOPPER_HOP_SPEED_X 0.07f
#define HOPPER_WAIT_MS 900			// on the ground between hops
#define HOPPER_SIGHT 176			// hops only while the player is this close (px, horizontally)
#define HOPPER_BBOX_WIDTH 14
#define HOPPER_BBOX_HEIGHT 14
#define HOPPER_BBOX_HEIGHT_SQUASH 6
#define HOPPER_DIE_TIMEOUT 500
#define HOPPER_KNOCKED_OUT_TIMEOUT 1500
#define HOPPER_KNOCK_SPEED 0.4f

#define HOPPER_STATE_WAIT 100
#define HOPPER_STATE_JUMP 110
#define HOPPER_STATE_SQUASHED 120
#define HOPPER_STATE_KNOCKED_OUT 130

/*
	AHopper - an enemy of this game (not from the original): a spring creature that waits on the
	ground, then hops towards the player when they are near (HOPPER_SIGHT), so it cannot be walked
	past on flat ground without timing.

	Stomped, it is squashed (removed after HOPPER_DIE_TIMEOUT); touched from the side or below, it
	hurts the player. The tail or a sliding shell knock it out (it falls through the level).
	Hitting a wall in the air bounces it back. Roles: IStompable, IDamageable.
*/
class AHopper : public AEnemyBase, public IStompable, public IDamageable
{
public:
	AHopper();

	// Right after spawning.
	void Init();
	void Tick(float DeltaMs) override;
	void Render() const override;

	int GetState() const { return State; }
	void SetState(int InState);

	// IStompable
	void OnStomped(IPlayer* Player, const FHitInfo& Hit) override;
	void OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;

	void OnCollisionHit(const FHitResult& Hit) override;

private:
	void KnockOut(int Direction);

	unsigned long long StateStartMs = 0;
	bool bOnGround = false;	// stood on something last step (it only hops from the ground)
};
