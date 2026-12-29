#pragma once

#include "GameClock.h"
#include "GameModeBase.h"

#include <string>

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
	// The level clock counts (APlatformerGameState).
	virtual bool CountsLevelTime() const { return true; }

	// Where the scene leads ([GAMEMODE] Class NextLevel): a level goes back to the world map when the
	// player dies or finishes it, the title opens the world map, the world map's game over "end"
	// goes to the title.
	const std::string& GetNextLevel() const { return NextLevel; }
	void SetNextLevel(const std::string& InNextLevel) { NextLevel = InNextLevel; }
	void OpenNextLevel() const;

private:
	ULONGLONG ReturnToMapStartMs = (ULONGLONG)-1;
	std::string NextLevel;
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
	bool CountsLevelTime() const override { return false; }	// no clock (no Hud to show it; it never counted)
};
