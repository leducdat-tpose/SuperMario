#pragma once

#include <map>
#include <string>

/*
	UGameInstance - what lives across levels (Unreal style). For now: the levels by name, from the
	game file's [SCENES] (id, file, name), and OpenLevel(name). The numeric id stays the level's
	identity in logs and in the finished-level record.
*/
class UGameInstance
{
public:
	static UGameInstance& Get();

	// Rejects "-" (it means "no level") and warns about a name used twice (the last one wins).
	void RegisterLevel(const std::string& Name, int Id);
	// The level's id, or -1.
	int FindLevelId(const std::string& Name) const;
	// Opens the level at the next step boundary (deferred like every scene switch). Logs an error
	// and returns false for an unknown name.
	bool OpenLevel(const std::string& Name);

private:
	std::map<std::string, int> Levels;
};
