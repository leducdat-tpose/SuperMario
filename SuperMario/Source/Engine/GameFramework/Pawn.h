#pragma once

#include "Actor.h"
#include "BoxMover.h"

class AController;

/*
	APawn - an actor a controller can possess (Unreal style). The controller drives it; the pawn
	knows who does (GetController).
*/
class APawn : public AActor
{
public:
	AController* GetController() const;
	// Called by AController::Possess / UnPossess.
	virtual void PossessedBy(AController* NewController);
	virtual void UnPossessed() { Controller = FActorHandle(); }

private:
	FActorHandle Controller;
};

/*
	ACharacter - a pawn with a collision box that moves and collides like the other movers
	(TBoxMover). The player character is one.
*/
class ACharacter : public TBoxMover<APawn>
{
};
