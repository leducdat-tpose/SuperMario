#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define FIREBALL_GRAVITY	0.001f
#define FIREBALL_SPEED		0.001f
#define FIREBALL_TIME_ENABLE 5000
#define FIREBALL_BBOX_WIDTH 8
#define FIREBALL_BBOX_HEIGHT 8

/*
	AFireBall - a piranha plant's fireball (moved from the legacy CFireBall, same behaviour and
	state-log values). Flies diagonally towards where the player was, at a constant speed (both
	velocities are assigned from the "accelerations" every step), through everything (it never scans
	for collisions), and vanishes after FIREBALL_TIME_ENABLE ms. When the player was exactly level
	with or above/below the plant (a zero distance), it does not move at all (the legacy aiming).
	IHarmful: touching it hurts the player.
*/
class AFireBall : public ABoxMoverActor, public IHarmful
{
public:
	AFireBall();
	// Right after spawning (the legacy constructor): aim by the distance to the player.
	void Init(float DistanceX, float DistanceY);

	void Tick(float DeltaMs) override;
	void Render() const override;

	// IHarmful
	void OnTouchedPlayer(IPlayer* Player, const FHitInfo& Hit) override;
	// Never called: a fireball does not scan (legacy IsCollidable 0).
	void OnCollisionHit(const FHitResult& Hit) override {}

private:
	unsigned long long DisableStartMs = 0;

	// What it looks like (Content/Flipbooks/FireBall).
	class UFlipbookComponent* Sprite = nullptr;
};
