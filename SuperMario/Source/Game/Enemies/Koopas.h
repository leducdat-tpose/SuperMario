#pragma once

#include "BoxMoverActor.h"
#include "EngineTypes.h"
#include "GameplayInterfaces.h"

class ACheckFall;

#define KOOPAS_GRAVITY 0.002f
#define KOOPAS_WALKING_SPEED 0.03f
#define PARAKOOPAS_FLY_SPEED 0.5f

#define KOOPAS_COMEBACK_TIME 7000

#define PARAKOOPAS_FLY_DELAY_TIME 2500

#pragma region BBOX
#define KOOPAS_BBOX_WIDTH 16
#define KOOPAS_BBOX_HEIGHT 26
#define KOOPAS_HIDE_BBOX_WIDTH 16
#define KOOPAS_HIDE_BBOX_HEIGHT 16
#define KOOPAS_BBOX_HEIGHT_DIE 16
#pragma endregion

#define KOOPAS_STATE_WALKING_RIGHT 100
#define KOOPAS_STATE_WALKING_LEFT 200
#define KOOPAS_STATE_HIDE 300
#define KOOPAS_STATE_HIDE_FLIP 400
#define KOOPAS_STATE_DIE 500
#define PARAKOOPAS_STATE_WALKING_RIGHT 600
#define PARAKOOPAS_STATE_WALKING_LEFT 700
#define PARAKOOPAS_STATE_FLY_LEFT 800
#define KOOPAS_STATE_HIDE_MOVING 900
#define PARAKOOPAS_STATE_FLY_RIGHT 1000
#define KOOPAS_STATE_HELD 1100


#pragma region ANIMATION_ID
#define KOOPAS_ANI_WALKING_LEFT 12000
#define KOOPAS_ANI_WALKING_RIGHT 12001
#define KOOPAS_ANI_HIDE 12002
#define KOOPAS_ANI_HIDE_MOVING 12003
#define KOOPAS_ANI_DIE 12004
#define PARAKOOPAS_ANI_WALKING_LEFT 12005
#define PARAKOOPAS_ANI_WALKING_RIGHT 12006
#define PARAKOOPAS_ANI_FLY_LEFT 12007
#define KOOPAS_ANI_HIDE_FLIP 12008
#define PARAKOOPAS_ANI_FLY_RIGHT 12009

#pragma endregion

/*
	AKoopas - the koopa and the parakoopa (moved from the legacy CKoopas, same behaviour and
	state-log values). Walks and turns at walls and at ledges (its ACheckFall sensor, kept beside it,
	falls when the ground ends); the parakoopa hops. Stomped it loses its wings, hides in its shell
	or (a shell) is kicked; a sliding shell damages everything it touches (FDamageEvent Shell); a
	resting shell can be carried by the player (IHoldable) and comes out after KOOPAS_COMEBACK_TIME.
	Roles: IStompable (the player), IDamageable (the tail), IHoldable (carried).

	Order: the legacy koopa was added to the scene list right after its checkfall, so its order key
	is set to that list position (after the sensor) and both update, collide and draw as before.
*/
class AKoopas : public ABoxMoverActor, public IStompable, public IDamageable, public IHoldable
{
public:
	AKoopas();
	// Right after spawning (the legacy constructor): spawns the sensor, then the first state.
	void Init(bool bInWings);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	void SetState(int InState);

	// IStompable
	void OnStomped(CMario* Player, CCollisionEvent* Event) override;
	void OnTouchedFromSide(CMario* Player, CCollisionEvent* Event) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;
	// IHoldable
	bool IsHeld() const override { return State == KOOPAS_STATE_HELD; }
	void SetHeldPosition(float X, float Y) override { SetActorLocation(FVector2D(X, Y)); }
	void Kick(int Dir) override { DirKicked = Dir; SetState(KOOPAS_STATE_HIDE_MOVING); }

	// The legacy OnCollisionWith.
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	ACheckFall* GetCheckFall() const;
	void UpdateCheckFall();
	void UpdateBoxSize();

	int State = -1;
	int DirKicked = 1;	// direction of the slide
	bool bWings = false;
	bool bFlying = false;
	unsigned long long FlyStartMs = (unsigned long long)-1;
	unsigned long long ComebackStartMs = (unsigned long long)-1;
	FActorHandle CheckFall;
};
