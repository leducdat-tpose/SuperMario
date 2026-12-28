#include "PlatformerGameMode.h"

#include "DataManager.h"
#include "Define.h"
#include "Game.h"
#include "PlayerCharacter.h"

void APlatformerGameMode::HandlePlayerDeath(APlayerCharacter* Player)
{
	CDataManager::getInstance()->AddLife(-1);
	ReturnToMapStartMs = FGameClock::NowMs();
}

void APlatformerGameMode::Tick(float DeltaMs)
{
	if (ReturnToMapStartMs != (ULONGLONG)-1 && FGameClock::NowMs() - ReturnToMapStartMs > MARIO_SWITCH_SCENE_OVERWORLD_TIME)
	{
		ReturnToMapStartMs = (ULONGLONG)-1;
		CGame::GetInstance()->InitiateSwitchScene(SCENE_INTRO);
	}
}
