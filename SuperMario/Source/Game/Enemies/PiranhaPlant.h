#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define PIRANHAPLANT_BBOX_WIDTH 16
#define PIRANHAPLANT_BBOX_HEIGHT 32
#define PIRANHAPLANT_GRAVITY 0.002f
#define PIRANHAPLANT_SHOOT_DELAY_TIME 2000
#define PIRANHAPLANT_HIBERNATE_TIME 4000
#define PIRANHAPLANT_STATE_HEAD_UP 100
#define PIRANHAPLANT_STATE_HEAD_DOWN 200
#define PIRANHAPLANT_STATE_UP 300
#define PIRANHAPLANT_STATE_DOWN 400
#define ID_ANI_PIRANHAPLANT_HEAD_UP 16000
#define ID_ANI_PIRANHAPLANT_HEAD_DOWN 16001
#define ID_ANI_PIRANHAPLANT_HEAD_UP_FLIP 16002
#define ID_ANI_PIRANHAPLANT_HEAD_DOWN_FLIP 16003
#define ID_ANI_PIRANHAPLANT_NOT_SHOOT 16004
#define PIRANHAPLANT_TYPE_SHOOT 1
#define PIRANHAPLANT_TYPE_NOT_SHOOT 2

/*
	APiranhaPlant - the piranha plant in a pipe (moved from the legacy CPiranhaPlant, same behaviour
	and state-log values). Rises out of its pipe, waits PIRANHAPLANT_SHOOT_DELAY_TIME ms, shoots a
	fireball at the player (the shooting type), sinks back, waits, and rises again. It faces the
	player every step: the state log shows HEAD_UP / HEAD_DOWN (the rise/sink phase is kept in its
	acceleration and the hibernate flag, as in the legacy code).
	IHarmful (touching it hurts the player) and IDamageable (the tail or a sliding shell kills it).

	It moves itself (y += vy * dt) before the legacy collision Process, whose free move does nothing
	for the plant (OnNoCollision is empty) and whose hits only count coverage.
*/
class APiranhaPlant : public ABoxMoverActor, public IHarmful, public IDamageable
{
public:
	APiranhaPlant();
	// Right after spawning (the legacy constructor).
	void Init(int InType);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	void SetState(int InState);

	// IHarmful
	void OnTouchedPlayer(CMario* Player, CCollisionEvent* Event) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;
	// The legacy OnCollisionWith (coverage only) and OnNoCollision (nothing).
	void OnCollisionHit(const FHitResult& Hit) override;
	void OnNoCollision(float DeltaMs) override {}

private:
	void CalPosPlayer();
	void GoUpAndDown();
	void Shoot();

	int State = -1;
	int Type = PIRANHAPLANT_TYPE_SHOOT;
	float DisXToPlayer = 0;
	float DisYToPlayer = 0;
	float InitY = 0;
	int bFlip = 0;
	bool bHibernate = false;
	unsigned long long ShootStartMs = (unsigned long long)-1;
};
