#include "InputMap.h"

void FInputMap::AddMapping(const std::string& Action, int Key)
{
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Action == Action && Mapping.Key == Key) return;
	}
	Mappings.push_back({ Action, Key });
}

void FInputMap::SetActionKeys(const std::string& Action, const std::vector<int>& Keys)
{
	size_t Place = Mappings.size();
	for (size_t i = Mappings.size(); i-- > 0;)
	{
		if (Mappings[i].Action != Action) continue;
		Mappings.erase(Mappings.begin() + i);
		Place = i;
	}
	std::vector<FMapping> New;
	for (int Key : Keys)
	{
		bool bSeen = false;
		for (const FMapping& Mapping : New) bSeen = bSeen || Mapping.Key == Key;
		if (!bSeen && Key != NoKey) New.push_back({ Action, Key });
	}
	if (New.empty()) New.push_back({ Action, NoKey });
	Mappings.insert(Mappings.begin() + Place, New.begin(), New.end());
}

std::vector<int> FInputMap::GetKeysForAction(const std::string& Action) const
{
	std::vector<int> Out;
	for (const FMapping& Mapping : Mappings)
	{
		if (Mapping.Action == Action && Mapping.Key != NoKey) Out.push_back(Mapping.Key);
	}
	return Out;
}

std::vector<std::string> FInputMap::GetActionsForKey(int Key) const
{
	std::vector<std::string> Out;
	if (Key == NoKey) return Out;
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
		if (Mapping.Action == Action && Mapping.Key != NoKey && IsKeyDown(Mapping.Key)) return true;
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
