#include "PlatformerGameMode.h"

#include "DataManager.h"
#include "Define.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "GameInstance.h"
#include "debug.h"
#include "PlayerCharacter.h"

void APlatformerGameMode::HandlePlayerDeath(APlayerCharacter* Player)
{
	CDataManager::getInstance()->AddLife(-1);
	ReturnToMapStartMs = FGameClock::NowMs();
}

void APlatformerGameMode::OpenNextLevel() const
{
	if (NextLevel.empty()) DebugOut(L"[ERROR] the scene's [GAMEMODE] names no next level\n");
	else UGameInstance::Get().OpenLevel(NextLevel);
}

void APlatformerGameMode::Tick(float DeltaMs)
{
	if (ReturnToMapStartMs != (ULONGLONG)-1 && FGameClock::NowMs() - ReturnToMapStartMs > MARIO_SWITCH_SCENE_OVERWORLD_TIME)
	{
		ReturnToMapStartMs = (ULONGLONG)-1;
		OpenNextLevel();
	}
}
