#include "Controller.h"

#include "Pawn.h"
#include "World.h"

AController::AController() : AActor(ENoDebugId::Tag)
{
	bCanEverTick = false;
}

void AController::Possess(APawn* InPawn)
{
	UnPossess();
	if (InPawn == nullptr) return;
	Pawn = InPawn->GetHandle();
	InPawn->PossessedBy(this);
}

void AController::UnPossess()
{
	if (APawn* Old = GetPawn()) Old->UnPossessed();
	Pawn = FActorHandle();
}

APawn* AController::GetPawn() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<APawn>(Pawn) : nullptr;
}

APlayerController::APlayerController()
{
	InputComponent = CreateComponent<UInputComponent>("Input");
}

void APlayerController::InputKey(int Key, EInputEvent Event)
{
	for (const std::string& Action : InputMap.GetActionsForKey(Key)) InputComponent->DispatchAction(Action, Event);
}
