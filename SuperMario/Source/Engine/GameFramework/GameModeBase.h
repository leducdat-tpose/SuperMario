#pragma once

#include "Actor.h"

/*
	AGameModeBase - the rules of the current level (Unreal style): what happens when the player
	dies, wins, ... One per world (UWorld::GetAuthGameMode). Like a controller it is not a gameplay
	object: no debug id, nothing to draw. It ticks every step (never filtered by range).
*/
class AGameModeBase : public AActor
{
public:
	AGameModeBase() : AActor(ENoDebugId::Tag) { bAlwaysTick = true; }
};
