#include "SaveGame.h"

#include <cstdio>
#include <windows.h>

#include "PlatformerGameInstance.h"
#include "Json.h"
#include "debug.h"

bool FSaveGame::bEnabled = false;

std::wstring FSaveGame::Path = L"../Saved/SaveGame.json";

bool FSaveGame::Save()
{
	if (!bEnabled) return false;
	size_t Slash = Path.find_last_of(L"/\\");
	if (Slash != std::wstring::npos) CreateDirectoryW(Path.substr(0, Slash).c_str(), nullptr);
	const UPlatformerGameInstance& Data = UPlatformerGameInstance::Get();
	const int World = Data.GetWorldId(), Coin = Data.GetCoins(), Life = Data.GetLives(), Point = Data.GetScore();
	const std::vector<int>& Gadgets = Data.GetCards();
	// Written next to the save, then moved over it: a crash while writing leaves the old save whole.
	const std::wstring TempPath = Path + L".tmp";
	FILE* File = nullptr;
	if (_wfopen_s(&File, TempPath.c_str(), L"w") != 0 || File == nullptr)
	{
		DebugOut(L"[ERROR] Cannot write %s\n", TempPath.c_str());
		return false;
	}
	fprintf(File, "{\n  \"version\": 1,\n  \"world\": %d,\n  \"coin\": %d,\n  \"life\": %d,\n  \"point\": %d,\n  \"gadgets\": [", World, Coin, Life, Point);
	for (size_t i = 0; i < Gadgets.size(); i++) fprintf(File, "%s%d", i ? ", " : "", Gadgets[i]);
	fprintf(File, "],\n  \"finishedLevels\": [");
	bool bFirst = true;
	for (const auto& Entry : Data.GetFinishedLevels())
	{
		if (!Entry.second) continue;
		fprintf(File, "%s%d", bFirst ? "" : ", ", Entry.first);
		bFirst = false;
	}
	fprintf(File, "]\n}\n");
	bool bWritten = ferror(File) == 0;
	bWritten = fclose(File) == 0 && bWritten;
	if (!bWritten || !MoveFileExW(TempPath.c_str(), Path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		DebugOut(L"[ERROR] Cannot write %s\n", Path.c_str());
		DeleteFileW(TempPath.c_str());
		return false;
	}
	DebugOut(L"[INFO] Game saved to %s\n", GetPath().c_str());
	return true;
}

// An existing save that cannot be used is left alone: no saving this run, so it is not overwritten
// (it may be damaged, or from a newer build).
bool FSaveGame::Reject(const wchar_t* Reason)
{
	DebugOut(L"[ERROR] %s: %s; ignored, and the game will not save over it\n", Path.c_str(), Reason);
	bEnabled = false;
	return false;
}

bool FSaveGame::Load()
{
	if (!bEnabled) return false;
	FJsonValue Root;
	std::string Error;
	if (GetFileAttributesW(Path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;	// no save yet
	if (!FJsonValue::ParseFile(GetPath(), Root, Error) || !Root.IsObject() || Root["version"].AsInt() != 1)
	{
		return Reject(L"not a version 1 save game");
	}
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
		return Reject(L"world, coin, life or point out of range");
	}
	std::vector<int> Finished;
	for (const FJsonValue& Level : Root["finishedLevels"].AsArray()) Finished.push_back(Level.AsInt());
	UPlatformerGameInstance::Get().LoadProgress(World, Coin, Life, Point, Gadgets, Finished);
	DebugOut(L"[INFO] Game loaded from %s\n", GetPath().c_str());
	return true;
}
