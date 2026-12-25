#include "GameplayInterfaces.h"
#pragma once

#include "GameObject.h"

/*
	Object that triggers scene switching
*/
class CPortal : public CGameObject, public ITrigger
{
	int scene_id;	// target scene to switch to 

	float width;
	float height;
public:
	ITrigger* AsTrigger() override { return this; }
	void OnPlayerTouch(CMario* Player, CCollisionEvent* Event) override;
	CPortal(float l, float t, float r, float b, int scene_id);
	virtual void Render();
	virtual void GetBoundingBox(float& l, float& t, float& r, float& b);

	void RenderBoundingBox(void);

	int GetSceneId() { return scene_id; }
	int IsBlocking() { return 0; }
	void SwitchScene(int index)
	{
		CGame::GetInstance()->InitiateSwitchScene(SCENE_INTRO);
	}
};