#pragma once

#include "Actor.h"

#include <string>


#define ENTITY_TYPE_TREE 0
#define ENTITY_TYPE_HELP_MESSAGE 1
#define ENTITY_TYPE_FINISH_MARK 2
#define ENTITY_TYPE_NUMBER_VERSION_3 3
#define ENTITY_TYPE_SELECT_OPTION 4

/*
	AIntroScene - the background picture of the world map or the title screen (moved from the
	legacy CIntroScene). No box, no tick.
*/
class AIntroScene : public AActor
{
public:
	AIntroScene();
	void Init(int InMapId) { MapId = InMapId; }
	void Render() const override;

private:
	int MapId = 0;
};

/*
	AIntroSceneEntity - a decoration of the world map or the title screen: tree, help message,
	finished-level mark, the "3" of the title, the game over menu's selection arrow (moved from the
	legacy CIntroSceneEntity). Hidden while disabled (the legacy enable flag, kept in state logs).
*/
class AIntroSceneEntity : public AActor
{
public:
	AIntroSceneEntity();
	void Init(int InType) { Type = InType; }
	void Render() const override;
	bool IsDebugEnabled() const override { return bEnabled; }
	void SetEnabled(bool bInEnabled) { bEnabled = bInEnabled; }
	// Drawn by its owner (DrawNow), not by the world: the game over menu's arrow, which the HUD
	// draws over its tint.
	void SetDrawnByOwner(bool bInDrawnByOwner) { bDrawnByOwner = bInDrawnByOwner; }
	void DrawNow() const;

private:
	int Type = ENTITY_TYPE_TREE;
	bool bEnabled = true;
	bool bDrawnByOwner = false;

	// What it looks like (Content/Flipbooks/WorldMap).
	class UFlipbookComponent* Sprite = nullptr;
};

// A node of the world map's path: where the player stands, its neighbours, the level it enters.
class CPath {
private:
	int idPath;
	float x;
	float y;
	int directUp;
	int directDown;
	int directRight;
	int directLeft;
	std::string levelName;	// the level it enters, or "-" (none)
	int isFinish;
public:
	CPath(int idPath, float x, float y, int directUp = 0, int directDown = 0, int directRight = 0, int directLeft = 0, const std::string& levelName = "-")
	{
		this->idPath = idPath;
		this->x = x;
		this->y = y;
		this->directUp = directUp;
		this->directDown = directDown;
		this->directRight = directRight;
		this->directLeft = directLeft;
		this->levelName = levelName;
		this->isFinish = 0;
	}
	int GetIdPath() const { return this->idPath; }
	float GetPathX()const { return this->x; }
	float GetPathY() const { return this->y; }
	int GetDirectUp() const { return this->directUp; }
	int GetDirectDown() const { return this->directDown; }
	int GetDirectRight() const { return this->directRight; }
	int GetDirectLeft() const { return this->directLeft; }
	const std::string& GetLevelName() const { return levelName; }
	bool HasLevel() const { return levelName != "-" && !levelName.empty(); }
	void SetFinish(int isFinish) { this->isFinish = isFinish; }
};