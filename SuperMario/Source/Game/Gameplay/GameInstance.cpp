#include "GameInstance.h"

#include "Game.h"
#include "debug.h"

UGameInstance& UGameInstance::Get()
{
	static UGameInstance Instance;
	return Instance;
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
