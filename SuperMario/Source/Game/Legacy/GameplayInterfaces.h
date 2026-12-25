#pragma once

/*
	Gameplay roles of the legacy objects, replacing the dynamic_cast type dispatch in the handlers
	(Unreal style: I prefix, one interface per role). An object returns itself from the matching
	CGameObject::As...() query; a migrated actor's proxy can implement the same roles, so the legacy
	code keeps working with objects it no longer knows by type.

	The reaction lives in the object that is hit (the coin knows what picking it up does); the code
	was moved there from CMario unchanged, side effects in the same order (the effect pool and the
	regression logs depend on that order).
*/

struct CCollisionEvent;
class CMario;

// An enemy the player can jump on. OnStomped: the player hit it from above (falling onto it);
// OnTouchedFromSide: any other contact (side, below). The enemy decides what happens to both sides.
class IStompable
{
public:
	virtual ~IStompable() = default;
	virtual void OnStomped(CMario* Player, CCollisionEvent* Event) = 0;
	virtual void OnTouchedFromSide(CMario* Player, CCollisionEvent* Event) = 0;
};

// Something the player collects by touching it: coin, mushroom, leaf, goal card.
class IPickup
{
public:
	virtual ~IPickup() = default;
	virtual void OnPickedUp(CMario* Player, CCollisionEvent* Event) = 0;
};
