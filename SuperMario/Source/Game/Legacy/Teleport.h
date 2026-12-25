#include "GameplayInterfaces.h"
#pragma once

#include "GameObject.h"
#include "PlayScene.h"

#define TELEPORT_BBOX_WIDTH 32
#define TELEPORT_BBOX_HEIGHT 16

class CTeleport :public CGameObject, public ITrigger
{
protected:
	void GetBoundingBox(float& l, float& t, float& r, float& b);
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects);
	void Render();
	void OnCollisionWith(LPCOLLISIONEVENT e);
	int IsCollidable() { return 1; }
	int IsBlocking() { return 0; }
public:
	ITrigger* AsTrigger() override { return this; }
	void OnPlayerTouch(CMario* Player, CCollisionEvent* Event) override;
	CTeleport(float x, float y):CGameObject(x,y){}
	void Teleport(float marioPosX, float marioPosY);
};
