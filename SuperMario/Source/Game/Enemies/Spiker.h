#pragma once

#include "GameplayActor.h"
#include "GameplayInterfaces.h"

#define SPIKER_GRAVITY 0.002f
#define SPIKER_WALKING_SPEED 0.03f
#define SPIKER_BBOX_WIDTH 15
#define SPIKER_BBOX_HEIGHT 10
#define SPIKER_PROBE_DEPTH 4			// how far below its feet it looks for ground (px)
#define SPIKER_KNOCKED_OUT_TIMEOUT 1500
#define SPIKER_KNOCK_SPEED 0.4f

#define SPIKER_STATE_WALKING 100
#define SPIKER_STATE_KNOCKED_OUT 120

/*
	ASpiker - an enemy of this game (not from the original): a slow beetle with spikes on its back.
	It walks back and forth on the piece of ground it stands on: it turns at walls and, unlike the
	goomba, at the end of the ground (it looks a few px ahead of its front foot,
	FCollisionSystem::AnyBlockingOverlap), so it guards a platform without falling off.

	It cannot be stomped: landing on it hurts the player, as does touching it or it walking into them.
	Only the tail or a sliding shell knock it out. Roles: IStompable (for the player's contact),
	IDamageable.
*/
class ASpiker : public AEnemyBase, public IStompable, public IDamageable
{
public:
	ASpiker();
	// Right after spawning: the walking direction (-1 left, 1 right).
	void Init(int InDirection);

	void Tick(float DeltaMs) override;
	void Render() const override;

	int GetState() const { return State; }

	// IStompable
	void OnStomped(IPlayer* Player, const FHitInfo& Hit) override;
	void OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;

	void OnCollisionHit(const FHitResult& Hit) override;

private:
	void Turn();
	bool HasGroundAhead() const;

	int Direction = -1;
	bool bOnGround = false;
	unsigned long long KnockedOutMs = 0;
};
