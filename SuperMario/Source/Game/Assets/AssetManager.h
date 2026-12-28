#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "Animation.h"
#include "Object.h"

/*
	UFlipbook - a named animation built by Tools/Animation (Content/Flipbooks/<Character>/<Name>.flipbook):
	frames of a sprite sheet with their times. Playback is shared by everyone drawing the same
	flipbook (the legacy CAnimation behaviour, kept so the pictures stay the same); it is registered
	under its legacy id too, for code that still draws by id.
*/
class UFlipbook : public UObject
{
public:
	const std::string& GetFlipbookName() const { return FlipbookName; }
	int GetLegacyId() const { return LegacyId; }
	void Render(float X, float Y) const { if (Animation != nullptr) Animation->Render(X, Y); }

private:
	friend class UAssetManager;
	std::string FlipbookName;	// "Goomba/Walking"
	int LegacyId = 0;
	LPANIMATION Animation = nullptr;	// owned by CAnimations
};

/*
	UAssetManager - loads the content a scene lists in its [ASSETS] section and finds it by name.
	A character folder (Content/Flipbooks/<Character>) adds its sprites (Sprites.json) and then its
	flipbooks (index.json order), like the legacy asset files did with [SPRITES] and [ANIMATIONS].
	Cleared with the sprites and animations when the scene changes.
*/
class UAssetManager
{
public:
	static UAssetManager& Get();

	// Whether Folder is a built character folder (it has an index.json).
	static bool IsCharacterFolder(const std::wstring& Folder);
	bool LoadCharacter(const std::wstring& Folder);

	// The flipbook "Character/Name", or nullptr (logged as an error).
	UFlipbook* FindFlipbook(const std::string& Name) const;
	void Clear() { Flipbooks.clear(); LoadedFolders.clear(); }

private:
	std::vector<std::wstring> LoadedFolders;	// a folder loads once per scene (components cache its flipbooks)
	std::map<std::string, std::unique_ptr<UFlipbook>> Flipbooks;
};
