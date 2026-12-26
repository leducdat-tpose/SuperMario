#pragma once

#include "EngineTypes.h"

class CGameObject;
class UWorld;

/*
	FItemFactory - the one place that creates the items spawned during play (by lucky boxes and
	gold bricks) and adds them to the current play scene (legacy objects) or its world (actors).
	Moving an item class to the new actor framework changes only this file and the scene loader.
*/
class FItemFactory
{
public:
	// A coin that pops out of a lucky box (flies up, falls back, vanishes on the box).
	static void SpawnBoxCoin(float X, float Y);
	static void SpawnMushroom(float X, float Y, bool bGreen);
	static void SpawnSuperLeaf(float X, float Y);
	// A piranha plant's fireball, aimed by the distance to the player.
	static void SpawnFireBall(float X, float Y, float DistanceX, float DistanceY);
	// The coin a gold brick turns into; the brick owns it (see ACoin::SetOwnedByBrick).
	static FActorHandle SpawnBrickCoin(float X, float Y);
	// The current play scene's world, or nullptr.
	static UWorld* GetPlayWorld();
};
