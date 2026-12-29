#include "InputConfig.h"

#include <fstream>
#include <sstream>

#include "InputKeys.h"
#include "InputMap.h"

namespace
{
	std::string Trim(const std::string& Text)
	{
		size_t Begin = Text.find_first_not_of(" \t\r");
		if (Begin == std::string::npos) return std::string();
		size_t End = Text.find_last_not_of(" \t\r");
		return Text.substr(Begin, End - Begin + 1);
	}
}

FInputConfig& FInputConfig::Get()
{
	static FInputConfig Instance;
	return Instance;
}

bool FInputConfig::LoadFile(const std::wstring& Path)
{
	Reset();
	std::ifstream File(Path);
	if (!File) return false;
	std::stringstream Text;
	Text << File.rdbuf();
	LoadText(Text.str());
	return true;
}

void FInputConfig::LoadText(const std::string& Text)
{
	Reset();
	std::istringstream Lines(Text);
	std::string Line;
	int LineNumber = 0;
	bool bInMappings = false;
	while (std::getline(Lines, Line))
	{
		LineNumber++;
		size_t Comment = Line.find_first_of(";#");
		if (Comment != std::string::npos) Line = Line.substr(0, Comment);
		Line = Trim(Line);
		if (Line.empty()) continue;
		if (Line[0] == '[')
		{
			bInMappings = Line == "[ActionMappings]";
			if (!bInMappings) Errors.push_back("line " + std::to_string(LineNumber) + ": unknown section " + Line);
			continue;
		}
		if (!bInMappings) continue;
		size_t Equals = Line.find('=');
		std::string Action = Trim(Line.substr(0, Equals));
		if (Equals == std::string::npos || Action.empty())
		{
			Errors.push_back("line " + std::to_string(LineNumber) + ": expected Action=Key, Key");
			continue;
		}
		FBinding Binding{ Action, {} };
		std::istringstream Keys(Line.substr(Equals + 1));
		std::string Name;
		bool bNamedKeys = false;
		while (std::getline(Keys, Name, ','))
		{
			Name = Trim(Name);
			if (Name.empty()) continue;
			bNamedKeys = true;
			int Key = FInputKeys::FromName(Name);
			if (Key < 0) Errors.push_back("line " + std::to_string(LineNumber) + ": unknown key " + Name);
			else Binding.Keys.push_back(Key);
		}
		// Only unknown keys: a typo must not leave the action without its default keys.
		if (bNamedKeys && Binding.Keys.empty()) continue;
		// A later line for the same action replaces the earlier one.
		for (size_t i = 0; i < Bindings.size(); i++)
		{
			if (Bindings[i].Action == Action) { Bindings.erase(Bindings.begin() + i); break; }
		}
		Bindings.push_back(Binding);
	}
}

void FInputConfig::ApplyTo(FInputMap& Map, std::vector<std::string>* OutErrors) const
{
	for (const FBinding& Binding : Bindings)
	{
		if (!Map.HasAction(Binding.Action))
		{
			if (OutErrors) OutErrors->push_back("unknown action " + Binding.Action);
			continue;
		}
		Map.SetActionKeys(Binding.Action, Binding.Keys);
	}
}
