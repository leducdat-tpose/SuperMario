#include "PlatformerGameState.h"

#include <ctime>

#include "GameInstance.h"
#include "Level.h"
#include "PlatformerGameMode.h"
#include "PlayerCharacter.h"

void APlatformerGameState::UpdateClock(float DeltaMs)
{
	ULevel* Scene = ULevel::GetCurrent();
	APlayerCharacter* Mario = Scene != nullptr ? Scene->GetPlayerCharacter() : nullptr;
	if (Mario != nullptr && Mario->GetState() != MARIO_STATE_DIE && Scene->GetGameMode()->CountsLevelTime() && UGameInstance::Get().GetIsPauseGame() == -1)
		ElapsedMs += (int)DeltaMs;
	RemainingSeconds = DEFAULT_TIME_PLAY - ElapsedMs / CLOCKS_PER_SEC;
	if (RemainingSeconds <= 0)
	{
		RemainingSeconds = 0;
		if (Mario != nullptr) Mario->SetState(MARIO_STATE_DIE);
	}
}
