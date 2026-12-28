#pragma once

#include "BoxMover.h"
#include "GameplayInterfaces.h"

class UFlipbookComponent;

/*
	AGameplayActor - base of the level's moving objects: a box mover (TBoxMover) that looks like a
	character of Content/Flipbooks (its Sprite) and has a state code (State, reported in state logs
	as before; -1 until set).

	The families: AEnemyBase (goomba, koopa, piranha plant, fireball), APickupBase (coin, mushroom,
	leaf, goal card) and ABlockBase (brick, lucky box).
*/
class AGameplayActor : public ABoxMoverActor
{
public:
	explicit AGameplayActor(const char* Character);
	int GetDebugState() const override { return State; }

protected:
	int State = -1;
	// What it looks like (Content/Flipbooks/<Character>).
	UFlipbookComponent* Sprite = nullptr;
};

// An enemy of the player (each enemy picks its roles: IStompable, IHarmful, IDamageable, ...).
class AEnemyBase : public AGameplayActor
{
public:
	using AGameplayActor::AGameplayActor;
};

// Something the player collects by touching it.
class APickupBase : public AGameplayActor, public IPickup
{
public:
	using AGameplayActor::AGameplayActor;
};

// A block of the level the player or a shell can hit.
class ABlockBase : public AGameplayActor
{
public:
	using AGameplayActor::AGameplayActor;
};
