#include "GameplayInterfaces.h"
#pragma once

#include "GameObject.h"
#include "Animation.h"
#include "Animations.h"
#include "LuckyBox.h"

#define ID_ANI_COIN 11000

#define COIN_GRAVITY	0.014f
#define COIN_SPEED		0.02f
#define TIME_FLY_UP		200

#define	COIN_WIDTH 10
#define COIN_BBOX_WIDTH 10
#define COIN_BBOX_HEIGHT 16

class CCoin : public CGameObject, public IPickup {
private:
	void OnCollisionWithLuckybox(LPCOLLISIONEVENT e);
protected:
	float ax;
	float ay;
	ULONGLONG fly_start;
	bool fromLuckyBox;
	// A coin shown by a gold brick (hidden button) belongs to the brick: collecting it only hides it,
	// so the brick can safely ask whether it was taken.
	bool bOwnedByBrick = false;
	bool bCollected = false;
	virtual void OnNoCollision(DWORD dt);
	virtual void OnCollisionWith(LPCOLLISIONEVENT e);
	virtual int IsCollidable() { return 1; };
public:
	CCoin(float x, float y, bool fromLuckyBox = false);
	void Render();
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects);
	void GetBoundingBox(float& l, float& t, float& r, float& b);
	int IsBlocking() { return 0; };
	IPickup* AsPickup() override { return this; }
	void OnPickedUp(CMario* Player, CCollisionEvent* Event) override;

	void SetOwnedByBrick() { bOwnedByBrick = true; }
	bool IsCollected() const { return bCollected; }
	void Delete() override
	{
		if (bOwnedByBrick) bCollected = true;
		else CGameObject::Delete();
	}
	// Removes the coin for real, also when a brick owns it.
	void ForceDelete() { CGameObject::Delete(); }
	bool IsCollisionEnabled() override { return !bCollected; }
};