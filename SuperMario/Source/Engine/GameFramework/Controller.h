#pragma once

#include <functional>

#include "Actor.h"
#include "InputComponent.h"
#include "InputMap.h"

/*
	AController - an actor that drives another actor, its pawn (Unreal style Possess). It is not a
	gameplay object: it takes no debug id (state logs and test lookups skip it), does not tick by
	default and draws nothing.
*/
class AController : public AActor
{
public:
	AController();

	virtual void Possess(AActor* InPawn);
	virtual void UnPossess() { Pawn = FActorHandle(); }
	AActor* GetPawn() const;
	template <typename T> T* GetPawnAs() const { return dynamic_cast<T*>(GetPawn()); }

private:
	FActorHandle Pawn;
};

/*
	APlayerController - the controller of the human player: turns key events into actions through
	its FInputMap and dispatches them to its UInputComponent (bound in SetupInputComponent).
	Held keys are polled once per step by ProcessHeldInput (the game decides what holding means).
*/
class APlayerController : public AController
{
public:
	APlayerController();

	// Call once the input map is filled: binds the actions (subclasses override).
	void InitInput() { InputComponent->ClearBindings(); SetupInputComponent(); }

	// A key went down or up: dispatches the actions mapped to it.
	virtual void InputKey(int Key, EInputEvent Event);
	// Once per simulation step, before the scene updates (CGame::ProcessKeyboard, see UGameEngine::RunStep).
	virtual void ProcessHeldInput(const std::function<bool(int)>& IsKeyDown) {}

	FInputMap& GetInputMap() { return InputMap; }
	const FInputMap& GetInputMap() const { return InputMap; }
	UInputComponent* GetInputComponent() const { return InputComponent; }

protected:
	virtual void SetupInputComponent() {}

	FInputMap InputMap;
	UInputComponent* InputComponent = nullptr;
};
