#include "Pawn.h"

#include "Controller.h"
#include "World.h"

AController* APawn::GetController() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<AController>(Controller) : nullptr;
}

void APawn::PossessedBy(AController* NewController)
{
	Controller = NewController != nullptr ? NewController->GetHandle() : FActorHandle();
}
