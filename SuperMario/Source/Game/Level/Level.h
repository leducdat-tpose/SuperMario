#pragma once
#include "GameplayInterfaces.h"


#include <vector>

#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "Textures.h"
#include "Object.h"
#include "Animations.h"
#include "Sprites.h"
#include "PlayerCharacter.h"
#include "Define.h"
#include "debug.h"
#include "Effects.h"
#include "IntroScene.h"
#include "OverGameMenu.h"

#include <memory>
#include <unordered_map>

class UWorld;
class ICollider;

/*
	ULevel - one level of the game (a scene file: the title, the world map, a stage): its actors in a
	UWorld, its tile map, its settings and rules (the game mode). UGameInstance creates every level
	at start-up and loads the current one (Load / Unload); the engine updates and draws it.
*/
class ULevel : public UObject
{
	int id;
	LPCWSTR sceneFilePath;
	CTextures* textures = CTextures::GetInstance();
	CAnimations* animations = CAnimations::GetInstance();
	vector<vector<LPSPRITE>> map;
	int numsRowInMap;
	int numsColInMap;
	float cameraIndexFollowY;

	vector<CPath*> listPaths;
	int currentIdPath;

	// The map's static actors (ground tiles, platforms), in creation order; they take their place in
	// the order when AddStaticObjects runs (the [OBJECTS] line of type PIPE, or the end of the file).
	vector<class AActor*> listStaticObjects;

	// The [LEVEL] settings of the scene file (camera, kill line).
	struct FLevelSettings
	{
		bool bFixedCamera = false;
		FVector2D CameraFixed;
		bool bCameraMaxX = false;
		float CameraMaxX = 0;
		bool bCameraFollowUp = false;
		float CameraTopMargin = 0, CameraMaxY = 0;
		bool bSecretRoomCamera = false;
		FVector2D SecretRoomCamera;
		bool bHasKillY = false;
		float KillY = 0;
	};
	FLevelSettings levelSettings;
	bool isDoneScene = false;
	bool isGameOver = false;
	bool bStaticObjectsAdded = false;
	// Every object of the scene is an actor of this world.
	std::unique_ptr<UWorld> world;

protected:
	// The player (an actor in the world; the world owns it).
	class APlayerCharacter* player;
	// The player's input (an actor in the world, no debug id).
	class APlatformerPlayerController* playerController = nullptr;
	class APlatformerGameMode* gameMode = nullptr;	// the world owns it
	// A hidden button
	FActorHandle hiddenbutton;	// the level's AHiddenButton
	//Player information or player status
	class AHud* hud;	// the world owns it
	// The level clock (no debug id; the world owns it).
	class APlatformerGameState* gameState = nullptr;
	//Game over menu
	class AOverGameMenu* gameOverMenu;	// the world owns it

	void _ParseSection_SPRITES(string line);
	void _ParseSection_ANIMATIONS(string line);
	void _ParseSection_ASSETS(string line);
	void _ParseSection_OBJECTS(string line);
	void _ParseSection_LEVEL(string line);
	void _ParseSection_GAMEMODE(string line);
	static const class FActorClassRegistry& GetObjectClasses();
	void _ParseSection_TILEMAP(string line);
	void _ParseSection_PATHOVERWORLD(string line);

	void LoadAssets(LPCWSTR assetFile);
	void LoadObjectsFromMap();
	void LoadTileCollision(const wstring& filePath);
	enum class ETileRole { Ground, PlatformBegin, PlatformMiddle, PlatformEnd, PlatformEndOneWay };
	std::unordered_map<int, ETileRole> tileRoles;
	// The tile map is drawn and collides only when all its rows were read.
	bool IsMapLoaded() const { return numsRowInMap > 0 && (int)map.size() >= numsRowInMap && (numsColInMap == 0 || (int)map[0].size() >= numsColInMap); }
	bool bLoading = false;
	// Gives the static map actors their place in the order, exactly once.
	void AddStaticObjects();
	void LoadMap(LPCWSTR filePath);
	void RenderMap();
public:
	ULevel(int id, LPCWSTR filePath);
	~ULevel();
	void Load();
	void Update(DWORD dt);
	void Render();
	void Unload();
	int GetId() const { return id; }

	// The player class itself, for the code that drives or shows it (keys, HUD, automation, state
	// log, camera). Gameplay code uses GetPlayerFacade. The world owns it and it is never destroyed
	// before Unload (no death or respawn path calls Destroy); a respawn must reset this pointer.
	class APlayerCharacter* GetPlayerCharacter() const { return player; }
	class APlayerController* GetPlayerController() const;
	// The player as gameplay code sees it (nullptr when there is none). Prefer it to GetPlayer.
	IPlayer* GetPlayerFacade() const;
	// The current play scene's player facade, or nullptr.
	static IPlayer* GetCurrentPlayer();
	// The current scene if it is a play scene, or nullptr.
	static ULevel* GetCurrent();
	class AHiddenButton* GetHiddenButton() const;
	class AOverGameMenu* GetGameOverMenu() const { return gameOverMenu; }
	void SetIsDone(bool isDoneScene) { this->isDoneScene = isDoneScene; }
	bool GetIsDone() const { return isDoneScene; }
	void SetIsGameOver(bool isGameOver) { this->isGameOver = isGameOver; }
	bool GetIsGameOver() const { return isGameOver; }
	void UpdateCameraPosition();
	// The scene's actors, updated and drawn by order key (see Update).
	UWorld* GetWorld() const { return world.get(); }
	void ResetCurrentIdPath() {
		currentIdPath = 0;
		UpdateCurrentIdPath(0);
	}
	// Moves along the world map's path (no effect outside the world map).
	void UpdateCurrentIdPath(int index);
	CPath* GetCurrentPath();
	// The scene's rules ([GAMEMODE]; a PlatformerGameMode when the file names none).
	class APlatformerGameMode* GetGameMode();
	// Puts the player on the current world-map path node.
	void SetPlayerPositionOnPath();
};



