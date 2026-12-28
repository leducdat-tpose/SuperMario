#include "Controller.h"

#include "World.h"

AController::AController() : AActor(ENoDebugId::Tag)
{
	bCanEverTick = false;
}

void AController::Possess(AActor* InPawn) { Pawn = InPawn != nullptr ? InPawn->GetHandle() : FActorHandle(); }

AActor* AController::GetPawn() const
{
	return GetWorld() != nullptr ? GetWorld()->Resolve(Pawn) : nullptr;
}

APlayerController::APlayerController()
{
	InputComponent = CreateComponent<UInputComponent>("Input");
}

void APlayerController::InputKey(int Key, EInputEvent Event)
{
	for (const std::string& Action : InputMap.GetActionsForKey(Key)) InputComponent->DispatchAction(Action, Event);
}
