#pragma once

#include "AssetIDs.h"	// DEFAULT_TIME_PLAY (seconds)
#include "GameStateBase.h"

/*
	APlatformerGameState - the state of one level: the level clock (moved out of the HUD). UpdateClock
	runs once per step after the world (ULevel::Update), also while paused, as the HUD did: the clock
	counts while the game mode counts level time, the player is alive and the game is not paused;
	at zero the player dies. The HUD shows GetRemainingSeconds.
*/
class APlatformerGameState : public AGameStateBase
{
public:
	void UpdateClock(float DeltaMs);
	int GetRemainingSeconds() const { return RemainingSeconds; }

private:
	int ElapsedMs = 0;
	int RemainingSeconds = DEFAULT_TIME_PLAY;
};
