#include <unordered_set>
#include <climits>
#include "Effects.h"
#include <algorithm>
#include "Log.h"
#include "DebugIds.h"
#include <cmath>
#include <iostream>
#include <fstream>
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
	int scene_id = atoi(tokens[7].c_str());
	CPath* path = new CPath(idPath, pathX, pathY, directUp, directDown, directRight, directLeft, scene_id);
	if (CDataManager::getInstance()->getIsFinishStage(scene_id))
	{
		world->SpawnActor<AIntroSceneEntity>(FVector2D(pathX, pathY))->Init(ENTITY_TYPE_FINISH_MARK);
	}
	listPaths.push_back(path);
}
/*
	Parse a line in section [OBJECTS]
*/
void CPlayScene::_ParseSection_OBJECTS(string line)
{
	vector<string> tokens = split(line);

	// skip invalid lines - an object set must have at least id, x, y
	if (tokens.size() < 2) return;

	int object_type = atoi(tokens[0].c_str());
	float x = (float)atof(tokens[1].c_str());
	float y = (float)atof(tokens[2].c_str());
	switch (object_type)
	{
	case OBJECT_TYPE_MARIO:
		if (player != NULL)
		{
			DebugOut(L"[ERROR] MARIO object was created before!\n");
			return;
		}
		if (id == SCENE_INTRO)
		{
			x = GetCurrentPath()->GetPathX();
			y = GetCurrentPath()->GetPathY();
		}
		// An actor: it takes its creation id here, where the legacy CMario was created and added to
		// the list (nothing in between), so it keeps its place in the order.
		player = world->SpawnActor<APlayerCharacter>(FVector2D(x, y));
		player->Init(id == SCENE_INTRO || id == SCENE_TITLE);

		DebugOut(L"[INFO] Player object has been created!\n");
		return;
	case OBJECT_TYPE_GOOMBA:
	case OBJECT_TYPE_PARAGOOMBA:
		// An actor: it takes its creation id here, in file order, like the legacy object did.
		world->SpawnActor<AGoomba>(FVector2D(x, y))->Init(object_type == OBJECT_TYPE_PARAGOOMBA);
		return;
	case OBJECT_TYPE_BRICK: world->SpawnActor<ABrick>(FVector2D(x, y))->Init(TYPE_NORMAL_BRICK); return;
	case OBJECT_TYPE_COIN:
		// An actor: it takes its creation id here, in file order, like the legacy object did.
		world->SpawnActor<ACoin>(FVector2D(x, y));
		return;
	case OBJECT_TYPE_LUCKYBOX: world->SpawnActor<ALuckyBox>(FVector2D(x, y))->Init(OBJECT_TYPE_COIN); return;
	case OBJECT_TYPE_KOOPAS:
	case OBJECT_TYPE_PARAKOOPAS:
		// An actor: it takes its creation id here (its sensor the next one), in file order.
		world->SpawnActor<AKoopas>(FVector2D(x, y))->Init(object_type == OBJECT_TYPE_PARAKOOPAS);
		return;
	case OBJECT_TYPE_MUSHROOM:
		world->SpawnActor<AMushroom>(FVector2D(x, y))->Init(false);
		return;
	case OBJECT_TYPE_PIRANHAPLANT:
		world->SpawnActor<APiranhaPlant>(FVector2D(x, y))->Init(PIRANHAPLANT_TYPE_SHOOT);
		return;
	case OBJECT_TYPE_FIREBALL:
		world->SpawnActor<AFireBall>(FVector2D(x, y))->Init(0, 0);
		return;
	case OBJECT_TYPE_SUPERLEAF:
		world->SpawnActor<ASuperLeaf>(FVector2D(x, y))->Init();
		return;
	case OBJECT_TYPE_LUCKYBOX_MUSHROOM: world->SpawnActor<ALuckyBox>(FVector2D(x, y))->Init(OBJECT_TYPE_MUSHROOM); return;
	case OBJECT_TYPE_PIRANHAPLANT_NOT_SHOOT:
		world->SpawnActor<APiranhaPlant>(FVector2D(x, y))->Init(PIRANHAPLANT_TYPE_NOT_SHOOT);
		return;
	case OBJECT_TYPE_TELEPORT: world->SpawnActor<ATeleport>(FVector2D(x, y)); return;
	case OBJECT_TYPE_HIDDENBUTTON:
	{
		AHiddenButton* button = world->SpawnActor<AHiddenButton>(FVector2D(x, y));
		button->Init();
		hiddenbutton = button->GetHandle();
		return;
	}
	case OBJECT_TYPE_GOLDBRICK: world->SpawnActor<ABrick>(FVector2D(x, y))->Init(TYPE_GOLD_BRICK); return;
	case OBJECT_TYPE_PIPE:
	{
		// Marks where the static map objects go in the draw order. They are added once; if the scene
		// has no such line, Load() appends them at the end.
		AddStaticObjects();
		return;
	}
	case OBJECT_TYPE_RANDOMGADGET: world->SpawnActor<ARandomGadget>(FVector2D(x, y)); return;
	case OBJECT_TYPE_PLATFORM:
	{
		float cell_width = (float)atof(tokens[3].c_str());
		float cell_height = (float)atof(tokens[4].c_str());
		int length = atoi(tokens[5].c_str());
		int sprite_begin = atoi(tokens[6].c_str());
		int sprite_middle = atoi(tokens[7].c_str());
		int sprite_end = atoi(tokens[8].c_str());

		world->SpawnActor<APlatform>(FVector2D(x, y))->Init(cell_width, cell_height, length, sprite_begin, sprite_middle, sprite_end, false);
		return;
	}

	case OBJECT_TYPE_PORTAL:
	{
		float r = (float)atof(tokens[3].c_str());
		float b = (float)atof(tokens[4].c_str());
		int scene_id = atoi(tokens[5].c_str());
		// The legacy portal: positioned at (left, top), its box centred there, size right - left by bottom - top.
		world->SpawnActor<APortal>(FVector2D(x, y))->Init(r - x, b - y);
		return;
	}
	case OBJECT_TYPE_MAP: world->SpawnActor<AIntroScene>(FVector2D(x, y))->Init(atoi(tokens[4].c_str())); return;
	case OBJECT_TYPE_MAP_ENTITY: world->SpawnActor<AIntroSceneEntity>(FVector2D(x, y))->Init(ENTITY_TYPE_TREE); return;
	case OBJECT_TYPE_HELP_MESSAGE: world->SpawnActor<AIntroSceneEntity>(FVector2D(x, y))->Init(ENTITY_TYPE_HELP_MESSAGE); return;
	case OBJECT_TYPE_SELECT_OPTION: world->SpawnActor<AIntroSceneEntity>(FVector2D(x, y))->Init(ENTITY_TYPE_SELECT_OPTION); return;
	case OBJECT_TYPE_NUM_VERSION: world->SpawnActor<AIntroSceneEntity>(FVector2D(x, y))->Init(ENTITY_TYPE_NUMBER_VERSION_3); return;
	case OBJECT_TYPE_PLAYER_INFORMATION:
	{
		hud = world->SpawnActor<AHud>(FVector2D(x, y));
		hud->Init();
		return;
	}
	case OBJECT_TYPE_GAMEOVER_MENU:
	{
		gameOverMenu = world->SpawnActor<AOverGameMenu>(FVector2D(x, y));
		gameOverMenu->Init();
		return;
	}
	case OBJECT_TYPE_EFFECT_SWITCH_SCENE: world->SpawnActor<AEffects>(FVector2D(x, y))->Init(EFFECT_TYPE_SWITCH_SCENE); return;
	default:
		DebugOut(L"[ERROR] Invalid object type: %d\n", object_type);
		return;
	}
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
	// The rules (no debug id), then the player's controller (no debug id); it possesses the player below.
	world->SetGameMode(world->SpawnActor<APlatformerGameMode>());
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
		}
	}

	f.close();
	AddStaticObjects();
	playerController->Possess(player);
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
// Distance from the top of the view at which the camera starts following the player up.
static constexpr float CAMERA_TOP_MARGIN = 60.0f;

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
	if (id == SCENE_1)
	{
		if (cx > 2495) cx = 2495;
		// Lock the bottom of the view to the ground; follow the player up only when they get within
		// CAMERA_TOP_MARGIN px of the top of the view (used to snap 105 px at once when cy crossed 150).
		cy = min(marioLocation.Y - CAMERA_TOP_MARGIN, 255.0f);
		if (cy < 0) cy = 0;
		if (mario->IsInSecretRoom())
		{
			cy = 416;
			cx = 2048;
		}
	}
	else if (id == SCENE_INTRO)
	{
		cx = 0;
		cy = 0;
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
	if (id == SCENE_1)
	{
		RenderMap();
	}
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
	hiddenbutton = FActorHandle();
	hud = NULL;
	gameOverMenu = NULL;
	DebugOut(L"[INFO] Scene %d unloaded! \n", id);
}

CPath* CPlayScene::GetCurrentPath()
{
	if (this->id != SCENE_INTRO) return nullptr;
	for (auto path : listPaths)
	{
		if (path == nullptr) continue;
		if (path->GetIdPath() == currentIdPath)
			return path;
	}
	return nullptr;
}
