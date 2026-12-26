#pragma once

/*
	Gameplay roles of the legacy objects, replacing the dynamic_cast type dispatch in the handlers
	(Unreal style: I prefix, one interface per role). An object returns itself from the matching
	CGameObject::As...() query; a migrated actor's proxy can implement the same roles, so the legacy
	code keeps working with objects it no longer knows by type.

	Rule: an object has at most ONE of the roles the player dispatches on (IStompable, IPressable,
	IPickup, IBumpable, IHarmful), otherwise the order of the player's checks would decide which
	reaction runs. CMario checks this in Debug builds. IDamageable and ITrigger are separate.

	The reaction lives in the object that is hit (the coin knows what picking it up does); the code
	was moved there from CMario unchanged, side effects in the same order (the effect pool and the
	regression logs depend on that order).
*/

#include "EngineTypes.h"

struct CCollisionEvent;
class CGameObject;

// What a player-facing role's handler gets from the collision, by value.
struct FHitInfo
{
	float NormalX = 0, NormalY = 0;	// as the player saw it (NormalY < 0: the player landed on it)
	float Time = 0;
};

// The player as the roles' handlers see it (CMario implements it; a future APlayer will too).
class IPlayer
{
public:
	virtual ~IPlayer() = default;
	virtual void GetPlayerPosition(float& X, float& Y) const = 0;
	virtual void SetPlayerPosition(float X, float Y) = 0;	// moved by the level (pipes)
	float GetPlayerX() const { float X, Y; GetPlayerPosition(X, Y); return X; }
	float GetPlayerY() const { float X, Y; GetPlayerPosition(X, Y); return Y; }
	virtual int GetLevel() const = 0;
	virtual void SetLevel(int Level) = 0;
	virtual int GetFacing() const = 0;
	virtual bool IsRunKeyHeld() const = 0;
	virtual bool IsSitting() const = 0;
	virtual bool IsInSecretRoom() const = 0;
	virtual void SetInSecretRoom(bool bInSecret) = 0;
	virtual bool HasFinishedLevel() const = 0;
	virtual void FinishLevel() = 0;
	virtual void Deflect(float Vy) = 0;		// bounce off something (vertical speed)
	virtual void DamagedMario() = 0;		// take a hit
	virtual void CollectCoin() = 0;
	virtual void StartKick() = 0;			// the kick pose (kicking a shell)
	virtual void HoldShell(FActorHandle Shell) = 0;
};

// An enemy the player can jump on. OnStomped: the player hit it from above (falling onto it);
// OnTouchedFromSide: any other contact (side, below). The enemy decides what happens to both sides.
class IStompable
{
public:
	virtual ~IStompable() = default;
	virtual void OnStomped(IPlayer* Player, const FHitInfo& Hit) = 0;
	virtual void OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit) = 0;
};

enum class EDamageType
{
	Tail,	// the tail form's swing (CHitBox)
	Shell	// a koopa shell; it only hurts while sliding, which the target checks on the causer
};

// Everything a target needs about the hit, by value (filled by the source when it hits), so the
// source can be a legacy object or an actor and the target never touches the source itself.
struct FDamageEvent
{
	EDamageType Type;
	int CauserState = 0;		// the shell's state (a shell only hurts while sliding)
	float CauserX = 0, CauserY = 0;	// the causer's position when it hit
	int CauserDirection = 1;	// the causer's facing (legacy nx)
	float NormalX = 0, NormalY = 0;	// the collision normal as the causer saw it
};

// The damage event a legacy causer delivers with a collision.
FDamageEvent MakeDamageEvent(EDamageType Type, CGameObject* Causer, const CCollisionEvent* Event);

// Something a tail swing or a shell can hit. Each class reacts only to the damage types the legacy
// handlers handled; other types do nothing.
class IDamageable
{
public:
	virtual ~IDamageable() = default;
	virtual void TakeDamage(const FDamageEvent& Damage) = 0;
};

// A block the player bumps from below (head first).
class IBumpable
{
public:
	virtual ~IBumpable() = default;
	virtual void OnBumpedByPlayer(IPlayer* Player, const FHitInfo& Hit) = 0;
};

// Something that hurts the player on contact: fireball, piranha plant.
class IHarmful
{
public:
	virtual ~IHarmful() = default;
	virtual void OnTouchedPlayer(IPlayer* Player, const FHitInfo& Hit) = 0;
};

// An area that does something when the player touches it: pipe teleport, level exit portal.
// Checked before the player's own blocking response, like the legacy teleport check.
class ITrigger
{
public:
	virtual ~ITrigger() = default;
	virtual void OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit) = 0;
};

// A switch the player presses by landing on it (the hidden button). Not an enemy, so it is not an
// IStompable.
class IPressable
{
public:
	virtual ~IPressable() = default;
	virtual void OnPressed(IPlayer* Player, const FHitInfo& Hit) = 0;		// landed on it
	virtual void OnTouched(IPlayer* Player, const FHitInfo& Hit) = 0;		// any other contact
};

// Something the player collects by touching it: coin, mushroom, leaf, goal card.
class IPickup
{
public:
	virtual ~IPickup() = default;
	virtual void OnPickedUp(IPlayer* Player, const FHitInfo& Hit) = 0;
};

// A shell the player can carry (not a dispatch role: the player takes it in IStompable's handler
// and then talks to it through this). IsHeld: it is in the held state; SetHeldPosition: follow the
// player's hands; Kick: let go of it, sliding in direction Dir (+1/-1).
class IHoldable
{
public:
	virtual ~IHoldable() = default;
	virtual bool IsHeld() const = 0;
	virtual void SetHeldPosition(float X, float Y) = 0;
	virtual void Kick(int Dir) = 0;
};
