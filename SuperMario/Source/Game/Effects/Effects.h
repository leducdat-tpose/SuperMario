#pragma once

#include <deque>

#include "Actor.h"
#include "EngineTypes.h"
#include "GameClock.h"

#define EFFECT_EXIST_TIME 350
#define EFFECT_GRAVITY 0.002f//This gravity is use for collecting point
#define EFFECT_CRUMB_GRAVITY 0.008f

#define EFFECT_TYPE_NONE 0
#define EFFECT_TYPE_POINT 100
#define EFFECT_TYPE_KABOOM 200
#define EFFECT_TYPE_BREAK_BRICK 300
#define EFFECT_TYPE_1UP 400
#define EFFECT_TYPE_TRANSFORM 500
#define EFFECT_TYPE_SWITCH_SCENE 600
#define EFFECT_TYPE_OTHER 700

#define ID_ANI_EFFECT 20000

#define ID_ANI_EFFECT_100_POINT (ID_ANI_EFFECT + 10)
#define ID_ANI_EFFECT_200_POINT (ID_ANI_EFFECT + 20)
#define ID_ANI_EFFECT_400_POINT (ID_ANI_EFFECT + 30)
#define ID_ANI_EFFECT_800_POINT (ID_ANI_EFFECT + 40)

#define ID_ANI_EFFECT_1000_POINT (ID_ANI_EFFECT + 50)
#define ID_ANI_EFFECT_2000_POINT (ID_ANI_EFFECT + 60)
#define ID_ANI_EFFECT_4000_POINT (ID_ANI_EFFECT + 70)
#define ID_ANI_EFFECT_8000_POINT (ID_ANI_EFFECT + 80)

#define ID_ANI_EFFECT_KABOOM (ID_ANI_EFFECT + 90)//e.g koopas hit goomba 
#define ID_ANI_EFFECT_BRICK_CRUMB (ID_ANI_EFFECT + 100)

#define ID_ANI_EFFECT_1UP (ID_ANI_EFFECT + 110)

#define ID_ANI_EFFECT_TRANSFORM (ID_ANI_EFFECT + 120)

/*
	AEffects - a short visual effect: points, kaboom, brick crumbs, 1-up, transform puff, and the
	fade-in of a scene switch (moved from the legacy CEffects, same behaviour and state-log values).
	No collision box. An effect of type NONE is idle and waits in FEffectPool to be played again.

	Kept from the legacy code on purpose: Reset does not clear the velocity, so a point effect that
	reuses a brick crumb keeps drifting sideways.

	Drawn among the world actors by order key (a layer below Effects), where the legacy list had it.
*/
class AEffects : public AActor
{
public:
	AEffects();
	// Right after spawning: a loader-placed effect (the scene switch fade) of that type.
	void Init(int InType) { Type = InType; }

	void Tick(float DeltaMs) override;
	void Render() const override;
	FVector2D GetDebugVelocity() const override { return Velocity; }
	void SetDebugVelocity(const FVector2D& InVelocity) override { Velocity = InVelocity; }

	// Plays the effect at (X, Y) (legacy SetValue; type NONE resets it). Points and 1-ups are
	// counted here, as before.
	void Play(float X, float Y, int InType, int InPoint, float InAx = 0.0f, float InAy = -EFFECT_GRAVITY);
	void Reset();

private:
	FVector2D Velocity;
	float Ax = 0;
	float Ay = 0;
	float AlphaSwitchScene = 1;
	int Type = EFFECT_TYPE_NONE;
	int Point = 0;
	ULONGLONG ExistStartMs = (ULONGLONG)-1;
};

/*
	FEffectPool - the 12 effects of the current play scene, reused round-robin (legacy CObjectPool).
	Spawned in the play world when the scene has loaded (or on first use); Reset forgets them when
	the scene unloads (the world frees them).
*/
class FEffectPool
{
public:
	static FEffectPool& Get();

	// Plays the next effect (round-robin: the oldest one is reused); see AEffects::Play.
	void Play(float X, float Y, int Type, int Point, float Ax = 0.0f, float Ay = -EFFECT_GRAVITY);
	// Four crumbs flying out of a broken brick.
	void SpawnBrickCrumbs(float X, float Y);
	void Init();
	void Reset();

private:
	// The next effect, or nullptr when there is no play world.
	AEffects* Acquire();
	static constexpr int PoolSize = 12;
	std::deque<FActorHandle> Effects;
	bool bInit = false;
};
