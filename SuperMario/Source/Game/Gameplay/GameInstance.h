#pragma once

#include <Windows.h>
#include <map>
#include <string>
#include <unordered_map>

class ULevel;


/*
	UGameInstance - what lives across levels (Unreal style): the game file (Load: settings, the
	levels of [SCENES] by id and name, the textures), switching levels (OpenLevel by name; the switch
	itself happens between steps, SwitchScene), and the pause and game over flags. Moved out of the
	legacy CGame. The numeric id stays the level's identity in logs and in the finished-level record.
*/
class UGameInstance
{
public:
	// The one instance: a UPlatformerGameInstance (PlatformerGameInstance.cpp).
	static UGameInstance& Get();
	virtual ~UGameInstance() = default;

	// Rejects "-" (it means "no level") and warns about a name used twice (the last one wins).
	void RegisterLevel(const std::string& Name, int Id);
	// The level's id, or -1.
	int FindLevelId(const std::string& Name) const;
	// Opens the level at the next step boundary (deferred like every scene switch). Logs an error
	// and returns false for an unknown name.
	bool OpenLevel(const std::string& Name);

	void Load(LPCWSTR gameFile);
	ULevel* GetCurrentLevel() { auto it = scenes.find(current_scene); return it != scenes.end() ? it->second : nullptr; }
	void SwitchScene();
	void InitiateSwitchScene(int scene_id);
	bool IsSceneSwitchPending() const { return next_scene >= 0 && next_scene != current_scene; }

	void PauseGame() { isPauseGame *= -1; }
	int GetIsPauseGame() const { return isPauseGame; }
	void SetIsGameOver(int InIsGameOver) { isGameOver = InIsGameOver; }
	int GetIsGameOver() const { return isGameOver; }

protected:
	UGameInstance() = default;

private:
	void _ParseSection_SETTINGS(std::string line);
	void _ParseSection_SCENES(std::string line);
	void _ParseSection_TEXTURES(std::string line);

	std::map<std::string, int> Levels;
	std::unordered_map<int, ULevel*> scenes;
	int current_scene = -1;	// none until the first switch
	int next_scene = -1;
	std::string startLevelName;	// [SETTINGS] start
	int isPauseGame = -1;
	int isGameOver = -1;
};
