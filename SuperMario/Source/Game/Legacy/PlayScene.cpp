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
#include "Player.h"
#include "RandomGadget.h"
#include "OverGameMenu.h"

#include "SampleKeyEventHandler.h"
#include "World.h"
#include "LegacyCollision.h"
#include "ActorProxy.h"
#include "BoxComponent.h"

using namespace std;

CPlayScene::CPlayScene(int id, LPCWSTR filePath) :
	CScene(id, filePath)
{
	player = NULL;
	hiddenbutton = FActorHandle();
	hud = NULL;
	gameOverMenu = NULL;
	cameraIndexFollowY = 0;
	key_handler = new CSampleKeyHandler(this);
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

	LoadAssets(path.c_str());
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
	int dynamicObject = 0;
	if(tokens.size() > 3)	dynamicObject = atoi(tokens[3].c_str());
	CGameObject* obj = NULL;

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
		player = world->SpawnActor<AMario>(FVector2D(x, y));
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
		obj = new CPlayer(x, y);
		hud = (CPlayer*)obj;
		break;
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

	// General object setup
	obj->SetPosition(x, y);

	obj->SetIsDynamicObject(dynamicObject);

	PushObject(obj);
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
	world->SetColliderGatherer([this](std::vector<ICollider*>& Out) { GatherColliders(Out); });
	// Same update range as the legacy objects (see Update): actors far from the player wait.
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
void CPlayScene::LoadObjectsFromMap()
{
	CSprites* sprites = CSprites::GetInstance();
	//This is for platform in map
	float posXSpriteBegin = 0;
	float posYSpriteBegin = 0;
	int idSpriteBegin = 0;
	int idSpriteMiddle = 0;
	int idSpriteEnd = 0;
	//
	for (int i = 0; i < numsRowInMap; i++)
	{
		int lengthPlatform = 0;
		for (int j = 0; j < numsColInMap; j++)
		{
			int idSprite = map[i][j]->GetID();
			switch (idSprite)
			{
			case 8:
			case 9:
			case 11:
			case 12:
			{
				AGround* obj = world->SpawnActor<AGround>(FVector2D(j * 16.0f, i * 16.0f));
				obj->Init(idSprite);
				listStaticObjects.push_back(obj);
				break;
			}
			case 24:
			case 42:
			case 93:
			case 95:
			case 97:
			case 98:
			case 103:
			case 109:
			case 110:
			case 116:
			case 117:
			{
				AGround* obj = world->SpawnActor<AGround>(FVector2D(j * 16.0f, i * 16.0f));
				obj->Init(idSprite);
				listStaticObjects.push_back(obj);
				break;
			}
			case 13:
			case 48:
			case 31:
			case 39:
			case 89:
			{
				idSpriteBegin = idSprite;
				posXSpriteBegin = j * TILE_WIDTH * 1.0f;
				posYSpriteBegin = i * TILE_HEIGHT * 1.0f;
				lengthPlatform += 1;
				break;
			}
			case 14:
			case 49:
			case 32:
			case 40:
			case 90:
			{
				idSpriteMiddle = idSprite;
				lengthPlatform += 1;
				break;
			}
			case 15:
			case 50:
			case 33:
			case 41:
			{
				idSpriteEnd = idSprite;
				lengthPlatform += 1;
				APlatform* obj = world->SpawnActor<APlatform>(FVector2D(posXSpriteBegin, posYSpriteBegin));
				obj->Init(16.0f, 16.0f, lengthPlatform, idSpriteBegin, idSpriteMiddle, idSpriteEnd, false);
				listStaticObjects.push_back(obj);
				lengthPlatform = 0;
				break;
			}
			case 91:
			{
				idSpriteEnd = idSprite;
				lengthPlatform += 1;
				APlatform* obj = world->SpawnActor<APlatform>(FVector2D(posXSpriteBegin, posYSpriteBegin));
				obj->Init(16.0f, 16.0f, lengthPlatform, idSpriteBegin, idSpriteMiddle, idSpriteEnd, true);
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
	// Every object is a potential collision target; CCollision::Scan skips the source itself.
	// Actors are targets for the legacy objects too, through inert proxies (not in objects).
	UpdateActorProxies();
	vector<LPGAMEOBJECT> coObjects;
	BuildCollisionTargets(coObjects);

	// Paused: the world does not tick at all (and the game clock stands still, see main.cpp);
	// only the HUD and the camera are updated.
	bool bWorldPaused = game->GetIsPauseGame() == 1;

	// Legacy objects and actors are updated in one pass, in the order the legacy list would have
	// had them (order keys, see FDebugIds): a class moved to an actor keeps its place in the update
	// order, so its interactions with legacy objects resolve exactly as before.
	// The actors of this step sorted by key. Actors entering during the loop have larger ids than
	// anything updated so far, so they are appended and the list stays sorted. Actors are not freed
	// during the loop (only at the step boundaries), so the pointers stay valid.
	stepActors.clear();
	size_t nextActorIndex = 0;
	if (!bWorldPaused && world)
	{
		RebuildLegacyColliders();	// actors' targets: the same snapshot as the legacy coObjects
		world->BeginStep((float)dt);
		world->ForEachActor([this](AActor* actor) { if (actor->HasBegunPlay()) stepActors.push_back(actor); });
		std::stable_sort(stepActors.begin(), stepActors.end(),
			OrderLess);
	}
	bInUpdateLoop = true;
	size_t nextObject = 0;
	while (!bWorldPaused)
	{
		// Actors spawned during the loop enter now and update in this loop, like objects pushed during it.
		if (world) world->EnterPendingSpawns(&stepActors);
		AActor* nextActor = nextActorIndex < stepActors.size() ? stepActors[nextActorIndex] : nullptr;
		LPGAMEOBJECT obj = nextObject < objects.size() ? objects[nextObject] : nullptr;
		if (obj == nullptr && nextActor == nullptr) break;
		// On a tie (only with an order key override) the actor goes first: it was added to the legacy
		// list before any object added at the same moment.
		if (obj != nullptr && (nextActor == nullptr || obj->GetListOrderKey() < nextActor->GetOrderKey()))
		{
			nextObject++;
			// The HUD is updated exactly once below; updating it here as well made the level timer run
			// twice as fast whenever the player was within 300 px of the HUD object.
			if (obj == hud) continue;
			if (abs(obj->GetPositionX() - player->GetActorLocation().X) <= 300)
				obj->Update(dt, &coObjects);
		}
		else
		{
			nextActorIndex++;
			world->TickActor(nextActor, (float)dt);	// skips pending-kill and filtered-out actors
		}
	}
	bInUpdateLoop = false;
	stepActors.clear();
	if (!bWorldPaused && world)
	{
		world->EndStep();
		// Legacy objects may be purged below; never keep colliders that point at them.
		legacyColliders.clear();
	}

	if(hud != nullptr)	hud->Update(dt);

	// skip the rest if scene was already unloaded (Mario::Update might trigger PlayScene::Unload)
	if (player == NULL) return;

	// Update camera to follow mario
	UpdateCameraPosition();

	PurgeDeletedObjects();
}
// Distance from the top of the view at which the camera starts following the player up.
static constexpr float CAMERA_TOP_MARGIN = 60.0f;

void CPlayScene::UpdateCameraPosition()
{
	float cx, cy;
	cameraIndexFollowY = 0;
	AMario* mario = GetMario();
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
	// Gameplay actors (layers below Effects) are drawn among the legacy objects where the legacy list
	// would have had them (by order key, see FDebugIds), so a migrated class keeps its place in the
	// draw order. Effects and debug actors (Effects layer and above) are drawn over the world, by layer.
	std::vector<const AActor*> actors;
	std::vector<const AActor*> overlays;
	if (world) world->ForEachActor([&](const AActor* actor)
	{
		(actor->RenderLayer >= ERenderLayer::Effects ? overlays : actors).push_back(actor);
	});
	std::stable_sort(actors.begin(), actors.end(),
		OrderLess);
	size_t next = 0;
	for (int i = 0; i < objects.size(); i++)
	{
		if (objects[i] == hud) continue;	// drawn last, over the world actors
		while (next < actors.size() && actors[next]->GetOrderKey() <= objects[i]->GetListOrderKey())
			actors[next++]->Render();
		objects[i]->Render();
	}
	while (next < actors.size()) actors[next++]->Render();
	std::stable_sort(overlays.begin(), overlays.end(),
		[](const AActor* a, const AActor* b) { return a->RenderLayer < b->RenderLayer; });
	for (const AActor* actor : overlays) actor->Render();
	if (hud != nullptr) hud->Render();
}

void CPlayScene::RebuildLegacyColliders()
{
	// Same targets a legacy object would see in its coObjects (CCollision::Scan filters the rest).
	legacyColliders.clear();
	legacyColliders.reserve(objects.size());
	for (LPGAMEOBJECT obj : objects) legacyColliders.emplace_back(new FLegacyCollider(obj));
}

void CPlayScene::UpdateActorProxies()
{
	if (!world) { actorProxies.clear(); return; }
	// Drop proxies of actors that are gone (freed: their handle no longer resolves).
	std::vector<std::unique_ptr<CActorProxy>> kept;
	for (auto& proxy : actorProxies)
	{
		if (world->Resolve(proxy->GetActorHandle()) != nullptr) kept.push_back(std::move(proxy));
	}
	actorProxies.swap(kept);
	// Add proxies for new boxes.
	std::unordered_set<const UBoxComponent*> known;
	known.reserve(actorProxies.size());
	for (const auto& proxy : actorProxies) known.insert(proxy->GetBox());
	world->ForEachActor([this, &known](AActor* actor)
	{
		if (!actor->HasBegunPlay()) return;
		for (const auto& component : actor->GetComponents())
		{
			UBoxComponent* box = dynamic_cast<UBoxComponent*>(component.get());
			if (box == nullptr || known.count(box) != 0) continue;
			actorProxies.emplace_back(new CActorProxy(world.get(), actor, box));
		}
	});
	std::stable_sort(actorProxies.begin(), actorProxies.end(),
		[](const std::unique_ptr<CActorProxy>& a, const std::unique_ptr<CActorProxy>& b) { return a->GetOrderKeyOfActor() != b->GetOrderKeyOfActor() ? a->GetOrderKeyOfActor() < b->GetOrderKeyOfActor() : a->GetDebugIdOfActor() < b->GetDebugIdOfActor(); });
}

void CPlayScene::BuildCollisionTargets(vector<LPGAMEOBJECT>& out)
{
	out.reserve(objects.size() + actorProxies.size());
	size_t next = 0;
#ifdef _DEBUG
	// The merge needs the list keys in non-decreasing order (objects are only appended, Purge keeps
	// order; objects added together, like the static map objects, share a key: no actor is between them).
	for (size_t i = 1; i < objects.size(); i++)
	{
		if (objects[i]->GetListOrderKey() < objects[i - 1]->GetListOrderKey())
			LOG(LogScene, Error, "list order keys decreasing at %d (object %d)", (int)i, objects[i]->GetDebugId());
	}
#endif
	for (LPGAMEOBJECT obj : objects)
	{
		// Proxies go before the first legacy object added to the list after their actor was created.
		while (next < actorProxies.size() && actorProxies[next]->GetOrderKeyOfActor() <= obj->GetListOrderKey())
			out.push_back(actorProxies[next++].get());
		out.push_back(obj);
	}
	while (next < actorProxies.size()) out.push_back(actorProxies[next++].get());
}

void CPlayScene::GatherColliders(std::vector<ICollider*>& Out)
{
	// An actor's targets in the order a legacy object's coObjects have (see BuildCollisionTargets):
	// the legacy colliders (this step's snapshot) with the actors' boxes merged in by order key, so
	// ties between targets resolve as they did before a class moved.
	// During the update loop the step's actor list is already sorted by id (actors entering mid-step
	// are appended and are not targets); outside it, build one.
	std::vector<AActor*> sorted;
	if (!bInUpdateLoop)
	{
		world->ForEachActor([&sorted](AActor* actor) { sorted.push_back(actor); });
		std::stable_sort(sorted.begin(), sorted.end(), OrderLess);
	}
	const std::vector<AActor*>& candidates = bInUpdateLoop ? stepActors : sorted;
	std::vector<AActor*> actors;
	for (AActor* actor : candidates) if (world->IsCollisionTarget(actor)) actors.push_back(actor);
	auto AddBoxes = [&Out](AActor* actor)
	{
		for (const auto& component : actor->GetComponents())
		{
			UBoxComponent* box = dynamic_cast<UBoxComponent*>(component.get());
			if (box != nullptr && box->IsColliderActive()) Out.push_back(box);
		}
	};
	size_t next = 0;
	for (const auto& collider : legacyColliders)
	{
		int key = collider->GetLegacyObject()->GetListOrderKey();
		while (next < actors.size() && actors[next]->GetOrderKey() <= key) AddBoxes(actors[next++]);
		Out.push_back(collider.get());
	}
	while (next < actors.size()) AddBoxes(actors[next++]);
}

AHiddenButton* CPlayScene::GetHiddenButton() const
{
	return world ? world->ResolveAs<AHiddenButton>(hiddenbutton) : nullptr;
}

IPlayer* CPlayScene::GetPlayerFacade() const { return player; }

void CPlayScene::SetPlayerPositionOnPath()
{
	player->SetPlayerPosition(GetCurrentPath()->GetPathX(), GetCurrentPath()->GetPathY());
}

IPlayer* CPlayScene::GetCurrentPlayer()
{
	CPlayScene* scene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	return scene != nullptr ? scene->GetPlayerFacade() : nullptr;
}

void CPlayScene::AddObject(LPGAMEOBJECT obj)
{
	PushObject(obj);
}

void CPlayScene::PushObject(LPGAMEOBJECT obj)
{
#ifdef _DEBUG
	// Re-adding an object would re-stamp its key (breaking the merge order) and list it twice.
	if (std::find(objects.begin(), objects.end(), obj) != objects.end())
	{
		LOG(LogScene, Error, "object %d added to the scene twice", obj->GetDebugId());
		return;
	}
#endif
	obj->SetListOrderKey(FDebugIds::ListOrderKeyNow());
	objects.push_back(obj);
}

/*
*	Clear all objects from this scene
*/
void CPlayScene::Clear()
{
	vector<LPGAMEOBJECT>::iterator it;
	for (it = objects.begin(); it != objects.end(); it++)
	{
		delete (*it);
	}
	objects.clear();
}

void CPlayScene::AddStaticObjects()
{
	if (bStaticObjectsAdded) return;
	// All of them at the list position the legacy code pushed them (one shared key; ties by id).
	for (AActor* actor : listStaticObjects) actor->SetOrderKey(FDebugIds::ListOrderKeyNow());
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
	// Actors first: their EndPlay may still look at legacy objects.
	if (world)
	{
		world->TearDown();
		actorProxies.clear();	// they point at the world
		world.reset();
	}
	legacyColliders.clear();
	actorProxies.clear();
	for (int i = 0; i < objects.size(); i++)
		delete objects[i];
	objects.clear();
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
	hiddenbutton = FActorHandle();
	hud = NULL;
	gameOverMenu = NULL;
	DebugOut(L"[INFO] Scene %d unloaded! \n", id);
}

bool CPlayScene::IsGameObjectDeleted(const LPGAMEOBJECT& o) { return o == NULL; }

void CPlayScene::PurgeDeletedObjects()
{
	vector<LPGAMEOBJECT>::iterator it;
	for (it = objects.begin(); it != objects.end(); it++)
	{
		LPGAMEOBJECT o = *it;
		if (o->IsDeleted())
		{
			delete o;
			*it = NULL;
		}
	}

	// NOTE: remove_if will swap all deleted items to the end of the vector
	// then simply trim the vector, this is much more efficient than deleting individual items
	objects.erase(
		std::remove_if(objects.begin(), objects.end(), CPlayScene::IsGameObjectDeleted),
		objects.end());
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
