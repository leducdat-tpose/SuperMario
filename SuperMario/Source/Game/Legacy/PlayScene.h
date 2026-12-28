#pragma once
#include "GameplayInterfaces.h"


#include <vector>

#include "Game.h"
#include "Textures.h"
#include "Scene.h"
#include "GameObject.h"
#include "Mario.h"
#include "TileMaps.h"
#include "Define.h"
#include "Effects.h"
#include "IntroScene.h"
#include "OverGameMenu.h"
#include "DataManager.h"

#include <memory>

class UWorld;
class FLegacyCollider;
class ICollider;

class CPlayScene : public CScene
{
	CGame* game = CGame::GetInstance();
	CTextures* textures = CTextures::GetInstance();
	CAnimations* animations = CAnimations::GetInstance();
	vector<vector<LPSPRITE>> map;
	int numsRowInMap;
	int numsColInMap;
	float cameraIndexFollowY;

	vector<LPGAMEOBJECT> objects;

	vector<CPath*> listPaths;
	int currentIdPath;

	// The map's static actors (ground tiles, platforms), in creation order; they take their place in
	// the order when AddStaticObjects runs (where the legacy list added them).
	vector<class AActor*> listStaticObjects;

	bool isDoneScene = false;
	bool isGameOver = false;
	bool bStaticObjectsAdded = false;
	// New-framework actors live here while the legacy objects are moved over class by class.
	std::unique_ptr<UWorld> world;
	// Legacy objects as colliders for new actors: built once per step, right before the world ticks,
	// and cleared right after it (objects are purged later in the step). Hit results are valid for the
	// whole world tick; gameplay code must not keep ICollider pointers beyond it.
	std::vector<std::unique_ptr<FLegacyCollider>> legacyColliders;
	void RebuildLegacyColliders();
	// Actors as collision targets for the legacy objects: one CActorProxy per actor box, kept for
	// the actor's lifetime (legacy code may keep pointers to its collision targets).
	std::vector<std::unique_ptr<class CActorProxy>> actorProxies;
	void UpdateActorProxies();
	// coObjects for this step: the legacy objects plus the proxies, each proxy at the position its
	// creation id gives it (so ties in the legacy sweep sort keep the order a legacy object had).
	void BuildCollisionTargets(vector<LPGAMEOBJECT>& out);
	// Every addition to objects goes through here (it stamps the list order key).
	void PushObject(LPGAMEOBJECT obj);
	// True while Update runs its object/actor loop (see Unload).
	bool bInUpdateLoop = false;
	// The step's actors sorted by id, valid while bInUpdateLoop (see Update).
	std::vector<class AActor*> stepActors;
	// Collision targets for actors (UWorld::SetColliderGatherer).
	void GatherColliders(std::vector<ICollider*>& Out);

protected:
	// The player (an actor in the world; the world owns it).
	class AMario* player;
	// A hidden button
	FActorHandle hiddenbutton;	// the level's AHiddenButton
	//Player information or player status
	class AHud* hud;	// the world owns it
	//Game over menu
	class AOverGameMenu* gameOverMenu;	// the world owns it

	void _ParseSection_SPRITES(string line);
	void _ParseSection_ANIMATIONS(string line);
	void _ParseSection_ASSETS(string line);
	void _ParseSection_OBJECTS(string line);
	void _ParseSection_TILEMAP(string line);
	void _ParseSection_PATHOVERWORLD(string line);

	void LoadAssets(LPCWSTR assetFile);
	void LoadObjectsFromMap();
	// Adds listStaticObjects to objects exactly once (they are then owned by objects).
	void AddStaticObjects();
	void LoadMap(LPCWSTR filePath);
	void RenderMap();
public:
	CPlayScene(int id, LPCWSTR filePath);
	~CPlayScene();
	virtual void Load();
	virtual void Update(DWORD dt);
	virtual void Render();
	virtual void Unload();

	// The player class itself, for the code that drives or shows it (keys, HUD, automation, state
	// log, camera). Gameplay code uses GetPlayerFacade. The world owns it and it is never destroyed
	// before Unload (no death or respawn path calls Destroy); a respawn must reset this pointer.
	class AMario* GetMario() const { return player; }
	// The player as gameplay code sees it (nullptr when there is none). Prefer it to GetPlayer.
	IPlayer* GetPlayerFacade() const;
	// The current play scene's player facade, or nullptr.
	static IPlayer* GetCurrentPlayer();
	class AHiddenButton* GetHiddenButton() const;
	class AOverGameMenu* GetGameOverMenu() const { return gameOverMenu; }
	void SetIsDone(bool isDoneScene) { this->isDoneScene = isDoneScene; }
	bool GetIsDone() const { return isDoneScene; }
	void SetIsGameOver(bool isGameOver) { this->isGameOver = isGameOver; }
	bool GetIsGameOver() const { return isGameOver; }
	void Clear();
	void PurgeDeletedObjects();
	void UpdateCameraPosition();
	void AddObject(LPGAMEOBJECT obj);
	// Actors of the new engine framework; updated among the legacy objects by order key (see Update).
	UWorld* GetWorld() const { return world.get(); }
	size_t GetObjectCount() const { return objects.size(); }
	const vector<LPGAMEOBJECT>& GetObjects() const { return objects; }
	void ResetCurrentIdPath() {
		currentIdPath = 0;
		UpdateCurrentIdPath(0);
	}
	void UpdateCurrentIdPath(int index) { 
		if (this->id != SCENE_INTRO) return;
		this->currentIdPath += index;
		SetPlayerPositionOnPath();
	}
	CPath* GetCurrentPath();
	// Puts the player on the current world-map path node.
	void SetPlayerPositionOnPath();
	static bool IsGameObjectDeleted(const LPGAMEOBJECT& o);
};

typedef CPlayScene* LPPLAYSCENE;

