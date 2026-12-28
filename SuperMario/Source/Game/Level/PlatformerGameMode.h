#pragma once

#include "GameClock.h"
#include "GameModeBase.h"

class APlayerCharacter;

/*
	APlatformerGameMode - the rules of the play scenes. HandlePlayerDeath: the player loses a life
	and, once the death animation had its time (MARIO_SWITCH_SCENE_OVERWORLD_TIME), the game goes
	back to the world map. (Moved out of the player; same timing: checked at the start of the step
	in which the time has passed, before the player's own tick.)
*/
class APlatformerGameMode : public AGameModeBase
{
public:
	void Tick(float DeltaMs) override;
	void HandlePlayerDeath(APlayerCharacter* Player);

	// How the scene behaves (the scene file's [GAMEMODE] picks the class).
	// The controller moves along the world map's path instead of moving the player.
	virtual bool UsesWorldMapControls() const { return false; }
	// Start leaves the scene for the world map (the title screen).
	virtual bool StartOpensWorldMap() const { return false; }
	// The small walking-only player of the map and title screens (no gravity).
	virtual bool UsesIntroPlayer() const { return false; }
	// The player stands on the current node of the scene's path ([PATHOVERWORLD]).
	virtual bool PlacesPlayerOnPath() const { return false; }
	// The HUD counts the level time.
	virtual bool CountsLevelTime() const { return true; }

private:
	ULONGLONG ReturnToMapStartMs = (ULONGLONG)-1;
};

// The world map: walk the path between levels, Jump enters one.
class AWorldMapGameMode : public APlatformerGameMode
{
public:
	bool UsesWorldMapControls() const override { return true; }
	bool UsesIntroPlayer() const override { return true; }
	bool PlacesPlayerOnPath() const override { return true; }
	bool CountsLevelTime() const override { return false; }
};

// The title screen: Start opens the world map.
class ATitleGameMode : public APlatformerGameMode
{
public:
	bool StartOpensWorldMap() const override { return true; }
	bool UsesIntroPlayer() const override { return true; }
};
