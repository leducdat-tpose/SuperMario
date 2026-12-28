#include <unordered_set>
#include <climits>
#include "Effects.h"
#include <algorithm>
#include "Log.h"
#include "DebugIds.h"
#include <cmath>
#include <iostream>
#include <fstream>
#include <sstream>
#include "AssetIDs.h"


#include "PlayScene.h"
#include "Utils.h"
#include "Textures.h"
#include "Sprites.h"
#include "Portal.h"
#include "Coin.h"
#include "Goomba.h"
#include "Mushroom.h"
#include "Platform.h"
#include "LuckyBox.h"
#include "Brick.h"
#include "Koopas.h"
#include "Ground.h"
#include "PiranhaPlant.h"
#include "FireBall.h"
#include "SuperLeaf.h"
#include "Teleport.h"
#include "HiddenButton.h"
#include "Hud.h"
#include "RandomGadget.h"
#include "OverGameMenu.h"

#include "ActorClassRegistry.h"
#include "GameInstance.h"
#include "PlatformerGameMode.h"
#include "PlatformerPlayerController.h"
#include "World.h"
#include "Casts.h"
#include "AssetManager.h"
#include "BoxComponent.h"

using namespace std;

// Hands CGame's key events to the scene's player controller (CGame still talks to a key handler).
class CPlayerInputRouter : public CSceneKeyHandler
{
public:
	explicit CPlayerInputRouter(CPlayScene* InScene) : CSceneKeyHandler(InScene), Scene(InScene) {}
	void KeyState(BYTE* states) override
	{
		if (APlayerController* Controller = Scene->GetPlayerController())
			Controller->ProcessHeldInput([](int Key) { return CGame::GetInstance()->IsKeyDown(Key) != 0; });
	}
	void OnKeyDown(int KeyCode) override
	{
		if (APlayerController* Controller = Scene->GetPlayerController()) Controller->InputKey(KeyCode, EInputEvent::Pressed);
	}
	void OnKeyUp(int KeyCode) override
	{
		if (APlayerController* Controller = Scene->GetPlayerController()) Controller->InputKey(KeyCode, EInputEvent::Released);
	}

private:
	CPlayScene* Scene;
};

CPlayScene::CPlayScene(int id, LPCWSTR filePath) :
	CScene(id, filePath)
{
	player = NULL;
	playerController = nullptr;
	gameMode = nullptr;
	hiddenbutton = FActorHandle();
	hud = NULL;
	gameOverMenu = NULL;
	cameraIndexFollowY = 0;
	key_handler = new CPlayerInputRouter(this);
	numsRowInMap = 0;
	numsColInMap = 0;
	currentIdPath = 0;
}

#define SCENE_SECTION_UNKNOWN -1
#define SCENE_SECTION_ASSETS	1
#define SCENE_SECTION_OBJECTS	2
#define SCENE_SECTION_TILEMAP 3
#define SCENE_SECTION_PATHOVERWORLD 4
#define SCENE_SECTION_LEVEL 5
#define SCENE_SECTION_GAMEMODE 6

#define ASSETS_SECTION_UNKNOWN -1
#define ASSETS_SECTION_SPRITES 1
#define ASSETS_SECTION_ANIMATIONS 2

#define MAX_SCENE_LINE 1024

// Order of actors: by order key, ties (the static map actors share one) by creation id.
static bool OrderLess(const AActor* a, const AActor* b)
{
	if (a->GetOrderKey() != b->GetOrderKey()) return a->GetOrderKey() < b->GetOrderKey();
	return a->GetDebugId() < b->GetDebugId();
}

void CPlayScene::_ParseSection_SPRITES(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 6) return; // skip invalid lines

	int ID = atoi(tokens[0].c_str());
	int l = atoi(tokens[1].c_str());
	int t = atoi(tokens[2].c_str());
	int r = atoi(tokens[3].c_str());
	int b = atoi(tokens[4].c_str());
	int texID = atoi(tokens[5].c_str());

	LPTEXTURE tex = CTextures::GetInstance()->Get(texID);
	if (tex == NULL)
	{
		DebugOut(L"[ERROR] Texture ID %d not found!\n", texID);
		return;
	}

	CSprites::GetInstance()->Add(ID, l, t, r, b, tex);
}

void CPlayScene::_ParseSection_ASSETS(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 1) return;

	wstring path = ToWSTR(tokens[0]);

	// A character folder built by Tools/Animation (Content/Flipbooks/<Character>), or a legacy
	// asset file with [SPRITES] and [ANIMATIONS].
	if (UAssetManager::IsCharacterFolder(path)) UAssetManager::Get().LoadCharacter(path);
	else LoadAssets(path.c_str());
}

void CPlayScene::_ParseSection_ANIMATIONS(string line)
{
	vector<string> tokens = split(line);

	if (tokens.size() < 3) return; // skip invalid lines - an animation must at least has 1 frame and 1 frame time

	//DebugOut(L"--> %s\n",ToWSTR(line).c_str());

	LPANIMATION ani = new CAnimation();

	int ani_id = atoi(tokens[0].c_str());
	for (int i = 1; i < tokens.size(); i += 2)	// why i+=2 ?  sprite_id | frame_time  
	{
		int sprite_id = atoi(tokens[i].c_str());
		int frame_time = atoi(tokens[i + 1].c_str());
		ani->Add(sprite_id, frame_time);
	}

	CAnimations::GetInstance()->Add(ani_id, ani);
}

void CPlayScene::_ParseSection_TILEMAP(string line)
{
	vector<string> tokens = split(line);
	if (tokens.size() < 8) return;
	LPCWSTR filePath = ToLPCWSTR(tokens[0]);
	int mapWidth = atoi(tokens[1].c_str());
	int mapHeight = atoi(tokens[2].c_str());
	int tileWidth = atoi(tokens[3].c_str());
	int tileHeight = atoi(tokens[4].c_str());
	int texID = atoi(tokens[5].c_str());
	int texWidth = atoi(tokens[6].c_str());
	int texHeight = atoi(tokens[7].c_str());

	this->numsColInMap = mapWidth / tileWidth;
	this->numsRowInMap = mapHeight / tileHeight;
	int numsColInTex = texWidth / tileWidth;
	int numsRowInTex = texHeight / tileHeight;
	int IDSprite = 0;

	LPTEXTURE tex = CTextures::GetInstance()->Get(texID);
	if (tex == NULL)
	{
		DebugOut(L"[ERROR] Texture ID %d not found!\n", texID);
		return;
	}
	for (int i = 0; i < numsRowInTex; i++)
	{
		for (int j = 0; j < numsColInTex; j++)
		{
			int ID = ID_SPRITE_TILE + IDSprite;
			CSprites::GetInstance()->Add(ID, tileWidth * j, tileHeight * i, tileWidth * (j + 1) - 1, tileHeight * (i + 1) - 1, tex);
			IDSprite++;
		}
	}
	// Optional 9th field: the tile collision table (no table: the map has no static geometry).
	tileRoles.clear();
	if (tokens.size() > 8) LoadTileCollision(ToWSTR(tokens[8]));
	LoadMap(filePath);
}

void CPlayScene::_ParseSection_PATHOVERWORLD(string line) {
	vector<string> tokens = split(line);
	if (tokens.size() < 8) return;
	int idPath = atoi(tokens[0].c_str());
	float pathX = (float)atof(tokens[1].c_str());
	float pathY = (float)atof(tokens[2].c_str());
	int directUp = atoi(tokens[3].c_str());
	int directDown = atoi(tokens[4].c_str());
	int directRight = atoi(tokens[5].c_str());
	int directLeft = atoi(tokens[6].c_str());
	// The level the node enters, by name ("-": none).
	CPath* path = new CPath(idPath, pathX, pathY, directUp, directDown, directRight, directLeft, tokens[7]);
	if (path->HasLevel() && UGameInstance::Get().FindLevelId(tokens[7]) < 0)
		DebugOut(L"[ERROR] path node %d: no level named %hs\n", idPath, tokens[7].c_str());
	if (path->HasLevel() && CDataManager::getInstance()->getIsFinishStage(UGameInstance::Get().FindLevelId(tokens[7])))
	{
		world->SpawnActor<AIntroSceneEntity>(FVector2D(pathX, pathY))->Init(ENTITY_TYPE_FINISH_MARK);
	}
	listPaths.push_back(path);
}
/*
	Parse a line in section [OBJECTS]
*/
// The classes a scene file can name in [OBJECTS] (see FActorClassRegistry). Every object takes its
// creation id when its line is read, in file order.
const FActorClassRegistry& CPlayScene::GetObjectClasses()
{
	static FActorClassRegistry Classes;
	static bool bRegistered = false;
	if (bRegistered) return Classes;
	bRegistered = true;
	using FFields = const vector<string>&;
	Classes.Register("Player", [](CPlayScene& S, float X, float Y, FFields)
	{
		if (S.player != NULL)
		{
			DebugOut(L"[ERROR] MARIO object was created before!\n");
			return;
		}
		// On the world map the player stands on the current path node.
		if (S.GetGameMode()->PlacesPlayerOnPath())
		{
			X = S.GetCurrentPath()->GetPathX();
			Y = S.GetCurrentPath()->GetPathY();
		}
		S.player = S.world->SpawnActor<APlayerCharacter>(FVector2D(X, Y));
		S.player->Init(S.GetGameMode()->UsesIntroPlayer());
		DebugOut(L"[INFO] Player object has been created!\n");
	});
	Classes.Register("Goomba", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AGoomba>(FVector2D(X, Y))->Init(false); });
	Classes.Register("ParaGoomba", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AGoomba>(FVector2D(X, Y))->Init(true); });
	// The koopa's sensor takes the next id.
	Classes.Register("Koopas", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AKoopas>(FVector2D(X, Y))->Init(false); });
	Classes.Register("ParaKoopas", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AKoopas>(FVector2D(X, Y))->Init(true); });
	Classes.Register("Brick", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ABrick>(FVector2D(X, Y))->Init(TYPE_NORMAL_BRICK); });
	Classes.Register("GoldBrick", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ABrick>(FVector2D(X, Y))->Init(TYPE_GOLD_BRICK); });
	Classes.Register("Coin", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ACoin>(FVector2D(X, Y)); });
	Classes.Register("LuckyBox", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ALuckyBox>(FVector2D(X, Y))->Init(OBJECT_TYPE_COIN); });
	Classes.Register("LuckyBoxMushroom", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ALuckyBox>(FVector2D(X, Y))->Init(OBJECT_TYPE_MUSHROOM); });
	Classes.Register("Mushroom", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AMushroom>(FVector2D(X, Y))->Init(false); });
	Classes.Register("SuperLeaf", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ASuperLeaf>(FVector2D(X, Y))->Init(); });
	Classes.Register("PiranhaPlant", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<APiranhaPlant>(FVector2D(X, Y))->Init(PIRANHAPLANT_TYPE_SHOOT); });
	Classes.Register("PiranhaPlantNoShoot", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<APiranhaPlant>(FVector2D(X, Y))->Init(PIRANHAPLANT_TYPE_NOT_SHOOT); });
	Classes.Register("FireBall", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AFireBall>(FVector2D(X, Y))->Init(0, 0); });
	// Teleport X Y [WindowLeft WindowTop WindowRight WindowBottom ToX ToY]
	Classes.Register("Teleport", [](CPlayScene& S, float X, float Y, FFields F)
	{
		ATeleport* Pipe = S.world->SpawnActor<ATeleport>(FVector2D(X, Y));
		if (F.size() >= 9)
		{
			auto N = [&F](int i) { return (float)atof(F[i].c_str()); };
			Pipe->SetDestination(FBox2D(FVector2D(N(3), N(4)), FVector2D(N(5), N(6))), FVector2D(N(7), N(8)));
		}
	});
	Classes.Register("HiddenButton", [](CPlayScene& S, float X, float Y, FFields)
	{
		AHiddenButton* Button = S.world->SpawnActor<AHiddenButton>(FVector2D(X, Y));
		Button->Init();
		S.hiddenbutton = Button->GetHandle();
	});
	// Marks where the static map geometry goes in the order (added once; without this line it
	// goes at the end of the file).
	Classes.Register("StaticGeometry", [](CPlayScene& S, float, float, FFields) { S.AddStaticObjects(); });
	Classes.Register("RandomGadget", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<ARandomGadget>(FVector2D(X, Y)); });
	// Platform X Y cellWidth cellHeight length spriteBegin spriteMiddle spriteEnd
	Classes.Register("Platform", [](CPlayScene& S, float X, float Y, FFields F)
	{
		S.world->SpawnActor<APlatform>(FVector2D(X, Y))->Init((float)atof(F[3].c_str()), (float)atof(F[4].c_str()), atoi(F[5].c_str()),
			atoi(F[6].c_str()), atoi(F[7].c_str()), atoi(F[8].c_str()), false);
	});
	// Portal Left Top Right Bottom SceneId: its box centred at (left, top), size right - left by bottom - top.
	Classes.Register("Portal", [](CPlayScene& S, float X, float Y, FFields F)
	{
		float R = (float)atof(F[3].c_str());
		float B = (float)atof(F[4].c_str());
		S.world->SpawnActor<APortal>(FVector2D(X, Y))->Init(R - X, B - Y);
	});
	// WorldMapPicture X Y unused MapId
	Classes.Register("WorldMapPicture", [](CPlayScene& S, float X, float Y, FFields F) { S.world->SpawnActor<AIntroScene>(FVector2D(X, Y))->Init(atoi(F[4].c_str())); });
	Classes.Register("WorldMapTree", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AIntroSceneEntity>(FVector2D(X, Y))->Init(ENTITY_TYPE_TREE); });
	Classes.Register("HelpMessage", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AIntroSceneEntity>(FVector2D(X, Y))->Init(ENTITY_TYPE_HELP_MESSAGE); });
	Classes.Register("SelectOption", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AIntroSceneEntity>(FVector2D(X, Y))->Init(ENTITY_TYPE_SELECT_OPTION); });
	Classes.Register("TitleNumber", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AIntroSceneEntity>(FVector2D(X, Y))->Init(ENTITY_TYPE_NUMBER_VERSION_3); });
	Classes.Register("Hud", [](CPlayScene& S, float X, float Y, FFields)
	{
		S.hud = S.world->SpawnActor<AHud>(FVector2D(X, Y));
		S.hud->Init();
	});
	Classes.Register("GameOverMenu", [](CPlayScene& S, float X, float Y, FFields)
	{
		S.gameOverMenu = S.world->SpawnActor<AOverGameMenu>(FVector2D(X, Y));
		S.gameOverMenu->Init();
	});
	Classes.Register("SceneFadeIn", [](CPlayScene& S, float X, float Y, FFields) { S.world->SpawnActor<AEffects>(FVector2D(X, Y))->Init(EFFECT_TYPE_SWITCH_SCENE); });
	return Classes;
}

/*
	Parse a line in section [LEVEL]: the level's settings, one per line (key, values).
		camera	fixed	X	Y			the view does not move
		cameraMaxX	X				the view's left edge stops at X
		cameraFollowUp	Margin	MaxY	the view's bottom is locked (top at most MaxY) and follows
										the player up within Margin px of the top
		cameraSecretRoom	X	Y		the view while the player is in the secret room
		killY	Y					the player dies below Y
*/
void CPlayScene::_ParseSection_LEVEL(string line)
{
	vector<string> tokens = split(line);
	if (tokens.empty() || tokens[0].empty()) return;
	auto N = [&tokens](size_t i) { return i < tokens.size() ? (float)atof(tokens[i].c_str()) : 0.0f; };
	FLevelSettings& L = levelSettings;
	const string& key = tokens[0];
	if (key == "camera" && tokens.size() >= 4 && tokens[1] == "fixed") { L.bFixedCamera = true; L.CameraFixed = FVector2D(N(2), N(3)); }
	else if (key == "cameraMaxX") { L.bCameraMaxX = true; L.CameraMaxX = N(1); }
	else if (key == "cameraFollowUp") { L.bCameraFollowUp = true; L.CameraTopMargin = N(1); L.CameraMaxY = N(2); }
	else if (key == "cameraSecretRoom") { L.bSecretRoomCamera = true; L.SecretRoomCamera = FVector2D(N(1), N(2)); }
	else if (key == "killY") { L.bHasKillY = true; L.KillY = N(1); }
	else DebugOut(L"[ERROR] Unknown [LEVEL] setting: %hs\n", key.c_str());
}

/*
	Parse a line in section [GAMEMODE]: the class of the scene's rules (PlatformerGameMode,
	WorldMapGameMode, TitleGameMode). It must come before the objects that depend on it (the
	player); without one the scene is a PlatformerGameMode level.
*/
void CPlayScene::_ParseSection_GAMEMODE(string line)
{
	vector<string> tokens = split(line);
	if (tokens.empty() || tokens[0].empty()) return;
	if (gameMode != nullptr)
	{
		DebugOut(L"[ERROR] [GAMEMODE] %hs: the scene already has a game mode (put [GAMEMODE] first in the file)\n", tokens[0].c_str());
		return;
	}
	if (tokens[0] == "PlatformerGameMode") gameMode = world->SpawnActor<APlatformerGameMode>();
	else if (tokens[0] == "WorldMapGameMode") gameMode = world->SpawnActor<AWorldMapGameMode>();
	else if (tokens[0] == "TitleGameMode") gameMode = world->SpawnActor<ATitleGameMode>();
	else
	{
		DebugOut(L"[ERROR] Unknown game mode %hs\n", tokens[0].c_str());
		return;
	}
	if (tokens.size() >= 2) gameMode->SetNextLevel(tokens[1]);
	world->SetGameMode(gameMode);
}

APlatformerGameMode* CPlayScene::GetGameMode()
{
	if (gameMode == nullptr && world)
	{
		if (bLoading) DebugOut(L"[WARNING] the scene's rules were needed before its [GAMEMODE] line: using PlatformerGameMode\n");
		gameMode = world->SpawnActor<APlatformerGameMode>();
		world->SetGameMode(gameMode);
	}
	return gameMode;
}

/*
	Parse a line in section [OBJECTS]: ClassName X Y [fields...]
*/
void CPlayScene::_ParseSection_OBJECTS(string line)
{
	vector<string> tokens = split(line);
	// skip invalid lines - an object needs at least class, x, y
	if (tokens.size() < 3) return;
	const FActorClassRegistry::FSpawnFunction* Spawn = GetObjectClasses().Find(tokens[0]);
	if (Spawn == nullptr)
	{
		DebugOut(L"[ERROR] Invalid object type: %hs\n", tokens[0].c_str());
		return;
	}
	(*Spawn)(*this, (float)atof(tokens[1].c_str()), (float)atof(tokens[2].c_str()), tokens);
}

void CPlayScene::LoadAssets(LPCWSTR assetFile)
{
	DebugOut(L"[INFO] Start loading assets from : %s \n", assetFile);

	ifstream f;
	f.open(assetFile);

	int section = ASSETS_SECTION_UNKNOWN;

	char str[MAX_SCENE_LINE];
	while (f.getline(str, MAX_SCENE_LINE))
	{
		string line(str);

		if (line[0] == '#') continue;	// skip comment lines	

		if (line == "[SPRITES]") { section = ASSETS_SECTION_SPRITES; continue; };
		if (line == "[ANIMATIONS]") { section = ASSETS_SECTION_ANIMATIONS; continue; };
		if (line[0] == '[') { section = SCENE_SECTION_UNKNOWN; continue; }

		//
		// data section
		//
		switch (section)
		{
		case ASSETS_SECTION_SPRITES: _ParseSection_SPRITES(line); break;
		case ASSETS_SECTION_ANIMATIONS: _ParseSection_ANIMATIONS(line); break;
		}
	}
	
	f.close();

	DebugOut(L"[INFO] Done loading assets from %s\n", assetFile);
}

CPlayScene::~CPlayScene() = default;	// UWorld is complete here (unique_ptr member)

void CPlayScene::Load()
{
	world = std::make_unique<UWorld>();
	levelSettings = FLevelSettings();
	bLoading = true;
	// The rules (no debug id), then the player's controller (no debug id); it possesses the player below.
	playerController = world->SpawnActor<APlatformerPlayerController>();
	APlatformerPlayerController::MakeDefaultInputMap(playerController->GetInputMap());
	playerController->InitInput();
	world->SetColliderGatherer([this](std::vector<ICollider*>& Out) { GatherColliders(Out); });
	// Actors more than 300 px (horizontally) from the player wait (the update range of the original game code).
	world->SetTickFilter([this](const AActor* Actor)
	{
		return player == nullptr || abs(Actor->GetActorLocation().X - player->GetActorLocation().X) <= 300;
	});
	DebugOut(L"[INFO] Start loading scene from : %s \n", sceneFilePath);

	ifstream f;
	f.open(sceneFilePath);

	// current resource section flag
	int section = SCENE_SECTION_UNKNOWN;

	char str[MAX_SCENE_LINE];
	while (f.getline(str, MAX_SCENE_LINE))
	{
		string line(str);

		if (line[0] == '#') continue;	// skip comment lines	
		if (line == "[ASSETS]") { section = SCENE_SECTION_ASSETS; continue; };
		if (line == "[OBJECTS]") { section = SCENE_SECTION_OBJECTS; continue; };
		if (line == "[TILEMAP]") { section = SCENE_SECTION_TILEMAP; continue; };
		if (line == "[PATHOVERWORLD]") { section = SCENE_SECTION_PATHOVERWORLD; continue; };
		if (line == "[LEVEL]") { section = SCENE_SECTION_LEVEL; continue; };
		if (line == "[GAMEMODE]") { section = SCENE_SECTION_GAMEMODE; continue; };
		if (line[0] == '[') { section = SCENE_SECTION_UNKNOWN; continue; }

		//
		// data section
		//
		switch (section)
		{
		case SCENE_SECTION_ASSETS: _ParseSection_ASSETS(line); break;
		case SCENE_SECTION_OBJECTS: _ParseSection_OBJECTS(line); break;
		case SCENE_SECTION_TILEMAP: _ParseSection_TILEMAP(line); break;
		case SCENE_SECTION_PATHOVERWORLD: _ParseSection_PATHOVERWORLD(line); break;
		case SCENE_SECTION_LEVEL: _ParseSection_LEVEL(line); break;
		case SCENE_SECTION_GAMEMODE: _ParseSection_GAMEMODE(line); break;
		}
	}

	f.close();
	AddStaticObjects();
	bLoading = false;
	if (GetGameMode()->GetNextLevel().empty())	// the default mode if the file named none
		DebugOut(L"[ERROR] %s: [GAMEMODE] names no next level (dying or finishing would go nowhere)\n", sceneFilePath);
	playerController->Possess(player);
	if (player != nullptr && levelSettings.bHasKillY) player->SetKillY(levelSettings.KillY);
	// Actors created by the loader enter the world now, so they are there on the first step.
	world->FlushPending();
	DebugOut(L"[INFO] Done loading scene  %s\n", sceneFilePath);
}

void CPlayScene::LoadMap(LPCWSTR filePath) {
	DebugOut(L"[INFO] Start loading map from : %s \n", filePath);
	CSprites* sprites = CSprites::GetInstance();
	ifstream f;
	f.open(filePath);
	if (f.fail())
	{
		f.close();
		return;
	}
	int ID = 0;
	int curRow = 0;
	int curCol = 0;
	string line;
	while (!f.eof())
	{
		getline(f, line);
		vector<LPSPRITE> spriteLine;
		stringstream ss(line);
		int n;
		while (ss >> n)
		{
			ID = n;
			spriteLine.push_back(sprites->Get(ID));
		}
		map.push_back(spriteLine);
	}
	f.close();
	LoadObjectsFromMap();
	return;
}
//This function only use to load static object, which has dynamic sprite e.g: ground, platform,... base on big picture(map)
//Not use for specific object has only 1 sprite such as coin, luckybox, goldbrick,...
// The collision table of the tile map (Content/Maps/*.collision): tile id -> role.
void CPlayScene::LoadTileCollision(const wstring& filePath)
{
	tileRoles.clear();
	ifstream f(filePath);
	if (!f)
	{
		DebugOut(L"[ERROR] Tile collision file %s not found\n", filePath.c_str());
		return;
	}
	string line;
	while (getline(f, line))
	{
		if (line.empty() || line[0] == '#') continue;
		stringstream ss(line);
		int tileId;
		string role;
		if (!(ss >> tileId >> role)) continue;
		if (tileRoles.count(tileId) != 0) DebugOut(L"[WARNING] %s: tile %d listed twice, the last role wins\n", filePath.c_str(), tileId);
		if (role == "ground") tileRoles[tileId] = ETileRole::Ground;
		else if (role == "platform-begin") tileRoles[tileId] = ETileRole::PlatformBegin;
		else if (role == "platform-middle") tileRoles[tileId] = ETileRole::PlatformMiddle;
		else if (role == "platform-end") tileRoles[tileId] = ETileRole::PlatformEnd;
		else if (role == "platform-end-oneway") tileRoles[tileId] = ETileRole::PlatformEndOneWay;
		else DebugOut(L"[ERROR] %s: unknown tile role %hs\n", filePath.c_str(), role.c_str());
	}
}

// The static level geometry made from the tile map (ground blocks, platforms), by the collision
// table. Objects with a single sprite (coins, lucky boxes, bricks) are in [OBJECTS] instead.
void CPlayScene::LoadObjectsFromMap()
{
	if (!IsMapLoaded()) return;
	// The platform being read along the row
	float posXSpriteBegin = 0;
	float posYSpriteBegin = 0;
	int idSpriteBegin = 0;
	int idSpriteMiddle = 0;
	int idSpriteEnd = 0;
	for (int i = 0; i < numsRowInMap; i++)
	{
		int lengthPlatform = 0;
		for (int j = 0; j < numsColInMap; j++)
		{
			int idSprite = map[i][j]->GetID();
			auto role = tileRoles.find(idSprite);
			if (role == tileRoles.end()) continue;
			switch (role->second)
			{
			case ETileRole::Ground:
			{
				AGround* obj = world->SpawnActor<AGround>(FVector2D(j * 16.0f, i * 16.0f));
				obj->Init(idSprite);
				listStaticObjects.push_back(obj);
				break;
			}
			case ETileRole::PlatformBegin:
				idSpriteBegin = idSprite;
				posXSpriteBegin = j * TILE_WIDTH * 1.0f;
				posYSpriteBegin = i * TILE_HEIGHT * 1.0f;
				lengthPlatform += 1;
				break;
			case ETileRole::PlatformMiddle:
				idSpriteMiddle = idSprite;
				lengthPlatform += 1;
				break;
			case ETileRole::PlatformEnd:
			case ETileRole::PlatformEndOneWay:
			{
				idSpriteEnd = idSprite;
				lengthPlatform += 1;
				APlatform* obj = world->SpawnActor<APlatform>(FVector2D(posXSpriteBegin, posYSpriteBegin));
				obj->Init(16.0f, 16.0f, lengthPlatform, idSpriteBegin, idSpriteMiddle, idSpriteEnd, role->second == ETileRole::PlatformEndOneWay);
				listStaticObjects.push_back(obj);
				lengthPlatform = 0;
				break;
			}
			}
		}
	}
}

void CPlayScene::Update(DWORD dt)
{
	// Paused: the world does not tick at all (and the game clock stands still, see main.cpp);
	// only the HUD and the camera are updated.
	bool bWorldPaused = game->GetIsPauseGame() == 1;
	if (!bWorldPaused && world)
	{
		world->BeginStep((float)dt);
		// The step's actors by order key. Actors entering during the loop have larger ids than
		// anything updated so far, so they are appended and the list stays sorted. Actors are not
		// freed during the loop (only at the step boundaries), so the pointers stay valid.
		stepActors.clear();
		world->ForEachActor([this](AActor* actor) { if (actor->HasBegunPlay()) stepActors.push_back(actor); });
		std::stable_sort(stepActors.begin(), stepActors.end(), OrderLess);
		bInUpdateLoop = true;
		for (size_t next = 0; ; next++)
		{
			// Actors spawned during the loop enter now and update in this loop.
			world->EnterPendingSpawns(&stepActors);
			if (next >= stepActors.size()) break;
			world->TickActor(stepActors[next], (float)dt);	// skips pending-kill and filtered-out actors
		}
		bInUpdateLoop = false;
		stepActors.clear();
		world->EndStep();
	}

	// The HUD is updated exactly once per step, after the world (also while paused).
	if (hud != nullptr) hud->UpdateHud((float)dt);

	// skip the rest if scene was already unloaded
	if (player == NULL) return;

	// Update camera to follow mario
	UpdateCameraPosition();
}

void CPlayScene::UpdateCameraPosition()
{
	float cx, cy;
	cameraIndexFollowY = 0;
	APlayerCharacter* mario = GetPlayerCharacter();
	FVector2D marioLocation = mario->GetActorLocation();
	cx = marioLocation.X;
	cy = marioLocation.Y;
	CGame* game = CGame::GetInstance();
	cx -= game->GetBackBufferWidth() / 2;
	cy -= game->GetBackBufferHeight() / 2;
	if (cx < 0) cx = 0;
	if (cy < 0) cy = 0;
	const FLevelSettings& L = levelSettings;
	if (L.bFixedCamera)
	{
		cx = L.CameraFixed.X;
		cy = L.CameraFixed.Y;
	}
	else
	{
		if (L.bCameraMaxX && cx > L.CameraMaxX) cx = L.CameraMaxX;
		// Lock the bottom of the view; follow the player up only when they get within the top
		// margin of the top of the view.
		if (L.bCameraFollowUp)
		{
			cy = min(marioLocation.Y - L.CameraTopMargin, L.CameraMaxY);
			if (cy < 0) cy = 0;
		}
		if (L.bSecretRoomCamera && mario->IsInSecretRoom())
		{
			cy = L.SecretRoomCamera.Y;
			cx = L.SecretRoomCamera.X;
		}
	}
	CGame::GetInstance()->SetCamPos(cx, cy);
}

void CPlayScene::RenderMap()
{
	D3DXVECTOR3 camPosition = game->GetCameraPositon();
	int startColDraw = (int)camPosition.x/TILE_WIDTH;
	// Tiles are drawn centred on j*16, so covering the view needs VIEW_WIDTH/16 + 2 more columns.
	int endColDraw = startColDraw + VIEW_WIDTH / TILE_WIDTH + 2;
	// Never read past the last column of the map, whatever the camera clamp is.
	if (numsColInMap > 0 && endColDraw > numsColInMap - 1) endColDraw = numsColInMap - 1;

	for (int i = 0; i < numsRowInMap; i++)
	{
		for (int j = startColDraw; j <= endColDraw; j++)
		{
			float x = (j - startColDraw) * TILE_WIDTH * 1.0f + camPosition.x - (int)camPosition.x % TILE_WIDTH;
			float y = i * TILE_HEIGHT * 1.0f;
			map[i][j]->Draw(x, y);
		}
	}
}

void CPlayScene::Render()
{
	// The tile map, if the scene has one ([TILEMAP]).
	if (IsMapLoaded()) RenderMap();
	// Gameplay actors (layers below Effects) are drawn by order key, the order the scene file and
	// play created them in. Effects and debug actors (Effects layer and above) are drawn over the
	// world, by layer; the HUD last.
	std::vector<const AActor*> actors;
	std::vector<const AActor*> overlays;
	if (world) world->ForEachActor([&](const AActor* actor)
	{
		if (actor == hud) return;
		(actor->RenderLayer >= ERenderLayer::Effects ? overlays : actors).push_back(actor);
	});
	std::stable_sort(actors.begin(), actors.end(), OrderLess);
	for (const AActor* actor : actors) actor->Render();
	std::stable_sort(overlays.begin(), overlays.end(),
		[](const AActor* a, const AActor* b) { return a->RenderLayer < b->RenderLayer; });
	for (const AActor* actor : overlays) actor->Render();
	if (hud != nullptr) hud->Render();
}

void CPlayScene::GatherColliders(std::vector<ICollider*>& Out)
{
	// An actor's targets: the boxes of the actors by order key, so ties between targets resolve
	// the same way every time. During the update loop the step's actor list is already sorted
	// (actors entering mid-step are appended and are not targets); outside it, build one.
	std::vector<AActor*> sorted;
	if (!bInUpdateLoop)
	{
		world->ForEachActor([&sorted](AActor* actor) { sorted.push_back(actor); });
		std::stable_sort(sorted.begin(), sorted.end(), OrderLess);
	}
	const std::vector<AActor*>& candidates = bInUpdateLoop ? stepActors : sorted;
	for (AActor* actor : candidates)
	{
		if (!world->IsCollisionTarget(actor)) continue;
		for (const auto& component : actor->GetComponents())
		{
			UBoxComponent* box = Cast<UBoxComponent>(component.get());
			if (box != nullptr && box->IsColliderActive()) Out.push_back(box);
		}
	}
}

AHiddenButton* CPlayScene::GetHiddenButton() const
{
	return world ? world->ResolveAs<AHiddenButton>(hiddenbutton) : nullptr;
}

IPlayer* CPlayScene::GetPlayerFacade() const { return player; }

APlayerController* CPlayScene::GetPlayerController() const { return playerController; }

void CPlayScene::UpdateCurrentIdPath(int index)
{
	if (!GetGameMode()->PlacesPlayerOnPath()) return;
	currentIdPath += index;
	SetPlayerPositionOnPath();
}

void CPlayScene::SetPlayerPositionOnPath()
{
	player->SetPlayerPosition(GetCurrentPath()->GetPathX(), GetCurrentPath()->GetPathY());
}

CPlayScene* CPlayScene::GetCurrent() { return Cast<CPlayScene>(CGame::GetInstance()->GetCurrentScene()); }

IPlayer* CPlayScene::GetCurrentPlayer()
{
	CPlayScene* scene = CPlayScene::GetCurrent();
	return scene != nullptr ? scene->GetPlayerFacade() : nullptr;
}

void CPlayScene::AddStaticObjects()
{
	if (bStaticObjectsAdded) return;
	// All of them at the list position the legacy code pushed them (one shared key; ties by id).
	for (AActor* actor : listStaticObjects) actor->SetOrderKey(FDebugIds::OrderKeyAfterLastId());
	bStaticObjectsAdded = true;
}

/*
	Unload scene. Sprites and animations are freed by CGame::SwitchScene; textures are global.
*/
void CPlayScene::Unload()
{
	// The update loop holds actor pointers and the world for the whole pass; scene switches are
	// deferred to between steps (CGame::InitiateSwitchScene), never run from inside an update.
	if (bInUpdateLoop) LOG(LogScene, Error, "Unload called during the update loop");
	if (world)
	{
		world->TearDown();
		world.reset();
	}
	// The effect pool's effects were objects of this scene: forget them, the next scene makes its own
	// (the pool used to keep the deleted effects and reuse them after a reload).
	FEffectPool::Get().Reset();
	// The static map actors were freed with the world.
	listStaticObjects.clear();
	bStaticObjectsAdded = false;
	map.clear();
	for (CPath* path : listPaths) delete path;
	listPaths.clear();
	// These pointed into the deleted objects and the freed world.
	player = NULL;
	playerController = nullptr;
	gameMode = nullptr;
	hiddenbutton = FActorHandle();
	hud = NULL;
	gameOverMenu = NULL;
	DebugOut(L"[INFO] Scene %d unloaded! \n", id);
}

CPath* CPlayScene::GetCurrentPath()
{
	if (!GetGameMode()->PlacesPlayerOnPath()) return nullptr;
	for (auto path : listPaths)
	{
		if (path == nullptr) continue;
		if (path->GetIdPath() == currentIdPath)
			return path;
	}
	return nullptr;
}
