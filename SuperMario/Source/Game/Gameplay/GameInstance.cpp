#include "GameInstance.h"

#include <fstream>

#include "Animations.h"
#include "AssetManager.h"
#include "DataManager.h"
#include "Define.h"
#include "Effects.h"
#include "InputSystem.h"
#include "PlayScene.h"
#include "Sprites.h"
#include "Textures.h"
#include "Utils.h"
#include "debug.h"

// The game data exists from start-up, as with the legacy CGame's global.
static LPDATAMANAGER dataManager = CDataManager::getInstance();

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
	InitiateSwitchScene(Id);
	return true;
}

#define MAX_GAME_LINE 1024


#define GAME_FILE_SECTION_UNKNOWN -1
#define GAME_FILE_SECTION_SETTINGS 1
#define GAME_FILE_SECTION_SCENES 2
#define GAME_FILE_SECTION_TEXTURES 3
#define GAME_FILE_SECTION_SCENES_TEXTURES 4

void UGameInstance::_ParseSection_SETTINGS(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 2) return;
	// start: the first level, by name (resolved once [SCENES] is read).
	if (tokens[0] == "start") startLevelName = tokens[1];
}

void UGameInstance::_ParseSection_TEXTURES(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 2) return;

	int texID = atoi(tokens[0].c_str());
	wstring path = ToWSTR(tokens[1]);

	CTextures::GetInstance()->Add(texID, path.c_str());
}

void UGameInstance::_ParseSection_SCENES(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 2) return;
	int id = atoi(tokens[0].c_str());
	LPCWSTR path = ToLPCWSTR(tokens[1]);   // file: ASCII format (single-byte char) => Wide Char
	
	LPSCENE scene = new CPlayScene(id, path);
	scenes[id] = scene;
	if (tokens.size() >= 3) RegisterLevel(tokens[2], id);
}

// Loads the game file: settings, the levels, the textures; then opens the start level.
void UGameInstance::Load(LPCWSTR gameFile)
{
	DebugOut(L"[INFO] Start loading game file : %s\n", gameFile);

	ifstream f;
	f.open(gameFile);
	char str[MAX_GAME_LINE];

	// current resource section flag
	int section = GAME_FILE_SECTION_UNKNOWN;

	while (f.getline(str, MAX_GAME_LINE))
	{
		string line(str);

		if (line[0] == '#') continue;	// skip comment lines	

		if (line == "[SETTINGS]") { section = GAME_FILE_SECTION_SETTINGS; continue; }
		if (line == "[TEXTURES]") { section = GAME_FILE_SECTION_TEXTURES; continue; }
		if (line == "[SCENES]") { section = GAME_FILE_SECTION_SCENES; continue; }
		if(line == "[SCENES_TEXTURES]") { section = GAME_FILE_SECTION_SCENES_TEXTURES; continue; }
		if (line[0] == '[')
		{
			section = GAME_FILE_SECTION_UNKNOWN;
			DebugOut(L"[ERROR] Unknown section: %s\n", ToLPCWSTR(line));
			continue;
		}

		//
		// data section
		//
		switch (section)
		{
		case GAME_FILE_SECTION_SETTINGS: _ParseSection_SETTINGS(line); break;
		case GAME_FILE_SECTION_SCENES: _ParseSection_SCENES(line); break;
		case GAME_FILE_SECTION_TEXTURES: _ParseSection_TEXTURES(line); break;
		}
	}
	f.close();
	next_scene = FindLevelId(startLevelName);
	if (next_scene < 0) DebugOut(L"[ERROR] start level %hs is not in [SCENES]\n", startLevelName.c_str());

	DebugOut(L"[INFO] Loading game file : %s has been loaded successfully\n", gameFile);

	SwitchScene();
}

void UGameInstance::SwitchScene()
{
	if (next_scene < 0 || next_scene == current_scene) return;
	DebugOut(L"[INFO] Switching to scene %d\n", next_scene);
	// A new scene never starts paused (pause is global).
	isPauseGame = -1;
	// Nothing to unload before the first scene.
	if (LPSCENE old = GetCurrentScene()) old->Unload();
	FEffectPool::Get().Reset();
	CSprites::GetInstance()->Clear();
	CAnimations::GetInstance()->Clear();
	UAssetManager::Get().Clear();	// its flipbooks were the animations just freed

	current_scene = next_scene;
	LPSCENE s = scenes[next_scene];
	FInputSystem::Get().SetKeyHandler(s->GetKeyEventHandler());
	s->Load();
	FEffectPool::Get().Init();
}

void UGameInstance::InitiateSwitchScene(int scene_id)
{
	next_scene = scene_id;
}

