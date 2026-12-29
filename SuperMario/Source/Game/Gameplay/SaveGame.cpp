#include "SaveGame.h"

#include <cstdio>
#include <windows.h>

#include "DataManager.h"
#include "Json.h"
#include "debug.h"

bool FSaveGame::bEnabled = false;

std::wstring FSaveGame::Path = L"../Saved/SaveGame.json";

bool FSaveGame::Save()
{
	if (!bEnabled) return false;
	size_t Slash = Path.find_last_of(L"/\\");
	if (Slash != std::wstring::npos) CreateDirectoryW(Path.substr(0, Slash).c_str(), nullptr);
	CDataManager* Data = CDataManager::getInstance();
	int World, Coin, Life, Point;
	std::vector<int> Gadgets;
	Data->GetData(World, Coin, Life, Point, Gadgets);
	FILE* File = nullptr;
	if (_wfopen_s(&File, GetPath().c_str(), L"w") != 0 || File == nullptr)
	{
		DebugOut(L"[ERROR] Cannot write %s\n", GetPath().c_str());
		return false;
	}
	fprintf(File, "{\n  \"version\": 1,\n  \"world\": %d,\n  \"coin\": %d,\n  \"life\": %d,\n  \"point\": %d,\n  \"gadgets\": [", World, Coin, Life, Point);
	for (size_t i = 0; i < Gadgets.size(); i++) fprintf(File, "%s%d", i ? ", " : "", Gadgets[i]);
	fprintf(File, "],\n  \"finishedLevels\": [");
	bool bFirst = true;
	for (const auto& Entry : Data->GetFinishedStages())
	{
		if (!Entry.second) continue;
		fprintf(File, "%s%d", bFirst ? "" : ", ", Entry.first);
		bFirst = false;
	}
	fprintf(File, "]\n}\n");
	fclose(File);
	DebugOut(L"[INFO] Game saved to %s\n", GetPath().c_str());
	return true;
}

bool FSaveGame::Load()
{
	if (!bEnabled) return false;
	FJsonValue Root;
	std::string Error;
	if (!FJsonValue::ParseFile(GetPath(), Root, Error)) return false;	// no save yet
	if (!Root.IsObject() || Root["version"].AsInt() != 1)
	{
		DebugOut(L"[ERROR] %s: not a version 1 save game, ignored\n", GetPath().c_str());
		return false;
	}
	CDataManager* Data = CDataManager::getInstance();
	std::vector<int> Gadgets;
	// The HUD draws exactly three cards and only knows these kinds: anything else is an empty slot.
	for (const FJsonValue& Gadget : Root["gadgets"].AsArray())
	{
		if (Gadgets.size() == 3) break;
		int Kind = Gadget.AsInt();
		bool bKnown = Kind == GADGET_MUSHROOM || Kind == GADGET_FLOWER || Kind == GADGET_STAR;
		if (!bKnown && Kind != GADGET_NONE) DebugOut(L"[WARNING] %s: unknown card %d, slot left empty\n", GetPath().c_str(), Kind);
		Gadgets.push_back(bKnown ? Kind : GADGET_NONE);
	}
	while (Gadgets.size() < 3) Gadgets.push_back(GADGET_NONE);
	int World = Root["world"].AsInt(1), Coin = Root["coin"].AsInt(), Life = Root["life"].AsInt(DEFAULT_LIFE), Point = Root["point"].AsInt();
	if (World < 1 || Coin < 0 || Life < 1 || Point < 0)
	{
		DebugOut(L"[ERROR] %s: world, coin, life or point out of range, ignored\n", GetPath().c_str());
		return false;
	}
	std::vector<int> Finished;
	for (const FJsonValue& Level : Root["finishedLevels"].AsArray()) Finished.push_back(Level.AsInt());
	Data->LoadData(World, Coin, Life, Point, Gadgets, Finished);
	DebugOut(L"[INFO] Game loaded from %s\n", GetPath().c_str());
	return true;
}
