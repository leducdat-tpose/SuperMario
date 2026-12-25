#pragma once

class CGameObject;
class CCoin;

/*
	FItemFactory - the one place that creates the items spawned during play (by lucky boxes and
	gold bricks) and adds them to the current play scene. Moving an item class to the new actor
	framework changes only this file and the scene loader.
*/
class FItemFactory
{
public:
	// A coin that pops out of a lucky box (flies up, falls back, vanishes on the box).
	static CGameObject* SpawnBoxCoin(float X, float Y);
	static CGameObject* SpawnMushroom(float X, float Y, bool bGreen);
	static CGameObject* SpawnSuperLeaf(float X, float Y);
	// The coin a gold brick turns into (owned by the brick, see CCoin::SetOwnedByBrick).
	static CCoin* SpawnBrickCoin(float X, float Y);
};
