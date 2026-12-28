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

private:
	ULONGLONG ReturnToMapStartMs = (ULONGLONG)-1;
};
