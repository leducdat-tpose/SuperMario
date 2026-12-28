#include "GameInstance.h"

#include "Game.h"
#include "debug.h"

UGameInstance& UGameInstance::Get()
{
	static UGameInstance Instance;
	return Instance;
}

void UGameInstance::RegisterLevel(const std::string& Name, int Id)
{
	if (Name.empty() || Name == "-")
	{
		DebugOut(L"[ERROR] level %d: \"%hs\" is not a level name\n", Id, Name.c_str());
		return;
	}
	if (Levels.count(Name) != 0) DebugOut(L"[WARNING] level name %hs is used twice, the last one wins\n", Name.c_str());
	Levels[Name] = Id;
}

int UGameInstance::FindLevelId(const std::string& Name) const
{
	auto It = Levels.find(Name);
	return It != Levels.end() ? It->second : -1;
}

bool UGameInstance::OpenLevel(const std::string& Name)
{
	int Id = FindLevelId(Name);
	if (Id < 0)
	{
		DebugOut(L"[ERROR] OpenLevel: no level named %hs\n", Name.c_str());
		return false;
	}
	CGame::GetInstance()->InitiateSwitchScene(Id);
	return true;
}
