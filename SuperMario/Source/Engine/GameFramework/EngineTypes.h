#pragma once

#include <cstdint>

/*
	Small engine-wide types shared by actors, components and the world.
*/

// Tick order within one simulation step. Movement and collision run in DuringPhysics; things that
// follow another object (attached hit boxes, a held shell, the camera) run in PostPhysics.
enum class ETickGroup : uint8_t
{
	PrePhysics,
	DuringPhysics,
	PostPhysics
};

// Draw order: lower layers first; inside a layer, actors draw in spawn order.
enum class ERenderLayer : uint8_t
{
	Background,
	Tiles,
	Blocks,
	Items,
	Enemies,
	Player,
	Effects,
	Foreground,
	HUD		// the top layer, drawn last; only AHud uses it (a second HUD actor would tie with it in spawn order)
};

enum class EEndPlayReason : uint8_t
{
	Destroyed,		// Destroy() was called
	WorldTornDown	// the world (scene) is unloaded
};

/*
	Weak reference to an actor: a slot index plus the slot's serial at spawn time. Resolve it with
	UWorld::Resolve, which returns nullptr once the actor is destroyed (the slot's serial changes).
	Replaces raw pointers for cross references (held shell, owner of a probe, ...).
*/
struct FActorHandle
{
	uint32_t Index = UINT32_MAX;
	uint32_t Serial = 0;

	bool IsSet() const { return Index != UINT32_MAX; }
	void Reset() { Index = UINT32_MAX; Serial = 0; }
	bool operator==(const FActorHandle& Other) const { return Index == Other.Index && Serial == Other.Serial; }
	bool operator!=(const FActorHandle& Other) const { return !(*this == Other); }
};
