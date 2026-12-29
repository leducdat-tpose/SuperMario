#include "Controller.h"

#include <algorithm>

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
	// No iterator is kept across the dispatch: a handler may send more key events (resuming from
	// pause replays the releases), which change DownKeys.
	const bool bWasDown = std::find(DownKeys.begin(), DownKeys.end(), Key) != DownKeys.end();
	if (Event == EInputEvent::Released && bWasDown) DownKeys.erase(std::find(DownKeys.begin(), DownKeys.end(), Key));
	if (Event == EInputEvent::Pressed && !bWasDown) DownKeys.push_back(Key);
	// Another key of the action is (still) down: the action is already pressed, or stays pressed.
	auto IsOtherKeyDown = [this, Key](int Other) {
		return Other != Key && std::find(DownKeys.begin(), DownKeys.end(), Other) != DownKeys.end();
	};
	for (const std::string& Action : InputMap.GetActionsForKey(Key))
	{
		if (InputMap.IsActionDown(Action, IsOtherKeyDown)) continue;
		InputComponent->DispatchAction(Action, Event);
	}
}
