#pragma once

#include "GameplayActor.h"
#include "GameplayInterfaces.h"

#define BUZZER_SPEED_X 0.04f
#define BUZZER_WAVE_HEIGHT 12.0f		// px above and below its line
#define BUZZER_WAVE_MS 1200.0f			// one up-and-down
#define BUZZER_BBOX_WIDTH 12
#define BUZZER_BBOX_HEIGHT 12
#define BUZZER_GRAVITY 0.002f
#define BUZZER_KNOCKED_OUT_TIMEOUT 1500
#define BUZZER_KNOCK_SPEED 0.2f

#define BUZZER_STATE_FLYING 100
#define BUZZER_STATE_KNOCKED_OUT 120

/*
	ABuzzer - an enemy of this game (not from the original): a bee that flies back and forth along
	a line (Range px either side of where it was placed) in a wave, through the level's geometry. It
	guards the air over gaps and platforms: the player has to time a jump under or over it.

	Its path is a function of the time since it spawned (no drift). Stomped, or hit by the tail or a
	sliding shell, it is knocked out and falls; touched otherwise, it hurts the player.
	Roles: IStompable, IDamageable.
*/
class ABuzzer : public AEnemyBase, public IStompable, public IDamageable
{
public:
	ABuzzer();
	// Right after spawning: how far it flies either side of its start (px), and its first direction.
	void Init(float InRange, int InDirection);

	void Tick(float DeltaMs) override;
	void Render() const override;

	int GetState() const { return State; }

	// IStompable
	void OnStomped(IPlayer* Player, const FHitInfo& Hit) override;
	void OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;

	void OnCollisionHit(const FHitResult& Hit) override {}

private:
	void KnockOut(float FromX);
	FVector2D PathAt(float Ms) const;

	FVector2D Origin;
	float Range = 48.0f;
	int Direction = -1;
	unsigned long long SpawnMs = 0;
	unsigned long long KnockedOutMs = 0;
};
