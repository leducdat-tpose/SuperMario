#include "AssetManager.h"

#include <fstream>

#include "Animations.h"
#include "Json.h"
#include "Sprites.h"
#include "Textures.h"
#include "debug.h"

UAssetManager& UAssetManager::Get()
{
	static UAssetManager Instance;
	return Instance;
}

bool UAssetManager::IsCharacterFolder(const std::wstring& Folder)
{
	std::ifstream Index(Folder + L"/index.json");
	return Index.good();
}

static bool ReadJson(const std::wstring& Path, FJsonValue& Out)
{
	std::string Error;
	if (FJsonValue::ParseFile(Path, Out, Error)) return true;
	DebugOut(L"[ERROR] %s: %hs\n", Path.c_str(), Error.c_str());
	return false;
}

bool UAssetManager::LoadCharacter(const std::wstring& Folder)
{
	for (const std::wstring& Loaded : LoadedFolders)
	{
		if (Loaded == Folder)
		{
			DebugOut(L"[WARNING] %s is already loaded\n", Folder.c_str());
			return true;
		}
	}
	LoadedFolders.push_back(Folder);
	DebugOut(L"[INFO] Loading flipbooks from %s\n", Folder.c_str());
	FJsonValue Sheet, Index;
	if (!ReadJson(Folder + L"/Sprites.json", Sheet) || !ReadJson(Folder + L"/index.json", Index)) return false;

	// Sprites first, as the legacy [SPRITES] section came before [ANIMATIONS].
	for (const FJsonValue& Sprite : Sheet["sprites"].AsArray())
	{
		int Id = Sprite["id"].AsInt();
		int TextureId = Sprite["texture"].AsInt();
		const std::vector<FJsonValue>& Rect = Sprite["rect"].AsArray();
		LPTEXTURE Texture = CTextures::GetInstance()->Get(TextureId);
		if (Texture == nullptr || Rect.size() != 4)
		{
			DebugOut(L"[ERROR] Texture ID %d not found!\n", TextureId);
			continue;
		}
		CSprites::GetInstance()->Add(Id, Rect[0].AsInt(), Rect[1].AsInt(), Rect[2].AsInt(), Rect[3].AsInt(), Texture);
	}

	const std::string Character = Index["character"].AsString();
	for (const FJsonValue& Entry : Index["flipbooks"].AsArray())
	{
		std::wstring File = Folder + L"/" + std::wstring(Entry.AsString().begin(), Entry.AsString().end()) + L".flipbook";
		FJsonValue Book;
		if (!ReadJson(File, Book)) continue;
		LPANIMATION Animation = new CAnimation();
		for (const FJsonValue& Frame : Book["frames"].AsArray())
			Animation->Add(Frame["sprite"].AsInt(), (DWORD)Frame["ms"].AsInt());
		std::unique_ptr<UFlipbook> Flipbook(new UFlipbook());
		Flipbook->FlipbookName = Book["name"].AsString();
		Flipbook->LegacyId = Book["legacyId"].AsInt();
		Flipbook->Animation = Animation;
		Flipbook->SetName(Flipbook->FlipbookName);
		CAnimations::GetInstance()->Add(Flipbook->LegacyId, Animation);
		Flipbooks[Flipbook->FlipbookName] = std::move(Flipbook);
	}
	return true;
}

UFlipbook* UAssetManager::FindFlipbook(const std::string& Name) const
{
	auto It = Flipbooks.find(Name);
	if (It != Flipbooks.end()) return It->second.get();
	DebugOut(L"[ERROR] Flipbook %hs not found\n", Name.c_str());
	return nullptr;
}
