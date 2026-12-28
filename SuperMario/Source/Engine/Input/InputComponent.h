#pragma once

#include <functional>
#include <string>
#include <vector>

#include "ActorComponent.h"

enum class EInputEvent
{
	Pressed,
	Released
};

/*
	UInputComponent - the actions an actor reacts to (Unreal style BindAction). The owning
	controller turns key events into actions (FInputMap) and calls DispatchAction; every handler
	bound to that action and event runs, in binding order.
*/
class UInputComponent : public UActorComponent
{
public:
	void BindAction(const std::string& Action, EInputEvent Event, std::function<void()> Handler)
	{
		Bindings.push_back({ Action, Event, std::move(Handler) });
	}
	void ClearBindings() { Bindings.clear(); }

	// Runs the handlers of Action for Event; returns whether any was bound.
	bool DispatchAction(const std::string& Action, EInputEvent Event) const
	{
		bool bHandled = false;
		for (const FBinding& Binding : Bindings)
		{
			if (Binding.Action == Action && Binding.Event == Event && Binding.Handler)
			{
				Binding.Handler();
				bHandled = true;
			}
		}
		return bHandled;
	}

private:
	struct FBinding
	{
		std::string Action;
		EInputEvent Event;
		std::function<void()> Handler;
	};
	std::vector<FBinding> Bindings;
};
