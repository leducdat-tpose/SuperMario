#pragma once

#include <functional>
#include <string>
#include <vector>

/*
	FInputMap - which keys trigger which named action (Unreal style action mappings, without
	axes or modifiers). Keys are DirectInput key codes. One key may trigger several actions and an
	action may have several keys; actions are reported in the order they were added.
*/
class FInputMap
{
public:
	void AddMapping(const std::string& Action, int Key);
	void Clear() { Mappings.clear(); }

	// The actions Key triggers, in mapping order.
	std::vector<std::string> GetActionsForKey(int Key) const;
	// Whether any key of Action is held, as IsKeyDown reports it.
	bool IsActionDown(const std::string& Action, const std::function<bool(int)>& IsKeyDown) const;
	bool HasAction(const std::string& Action) const;
	// Every action name, once each, in mapping order.
	std::vector<std::string> GetActions() const;

private:
	struct FMapping
	{
		std::string Action;
		int Key;
	};
	std::vector<FMapping> Mappings;
};
