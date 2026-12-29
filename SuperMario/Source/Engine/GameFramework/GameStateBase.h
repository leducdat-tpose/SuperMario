#pragma once

#include "Actor.h"

/*
	AGameStateBase - the state of the current level (Unreal style): what the level's rules and the
	HUD read, such as the level clock. One per world (UWorld::GetGameState). Not a gameplay object
	(no debug id), nothing to draw, not ticked by the world: the level updates it at a fixed point of
	the step.
*/
class AGameStateBase : public AActor
{
public:
	AGameStateBase() : AActor(ENoDebugId::Tag) { bCanEverTick = false; }
};
