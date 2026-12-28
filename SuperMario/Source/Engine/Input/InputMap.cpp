#include "InputMap.h"

void FInputMap::AddMapping(const std::string& Action, int Key)
{
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Action == Action && Mapping.Key == Key) return;
	}
	Mappings.push_back({ Action, Key });
}

std::vector<std::string> FInputMap::GetActionsForKey(int Key) const
{
	std::vector<std::string> Out;
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Key == Key) Out.push_back(Mapping.Action);
	}
	return Out;
}

bool FInputMap::IsActionDown(const std::string& Action, const std::function<bool(int)>& IsKeyDown) const
{
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Action == Action && IsKeyDown(Mapping.Key)) return true;
	}
	return false;
}

std::vector<std::string> FInputMap::GetActions() const
{
	std::vector<std::string> Out;
	for (const FMapping& Mapping : Mappings)
	{
		bool bSeen = false;
		for (const std::string& Name : Out) bSeen = bSeen || Name == Mapping.Action;
		if (!bSeen) Out.push_back(Mapping.Action);
	}
	return Out;
}

bool FInputMap::HasAction(const std::string& Action) const
{
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Action == Action) return true;
	}
	return false;
}
