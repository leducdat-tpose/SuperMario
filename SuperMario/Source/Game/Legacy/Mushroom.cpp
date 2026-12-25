#include "ObjectPool.h"
#include "Mario.h"
#include "Coverage.h"
#include "Mushroom.h"

CMushroom::CMushroom(float x, float y, bool isGreen) :CGameObject(x, y)
{
	this->dynamicObject = 1;
	this->ax = 0;
	this->ay = MUSHROOM_GRAVITY;
	this->isGreen = isGreen;
	SetState(MUSHROOM_STATE_WALKING);
}

void CMushroom::GetBoundingBox(float& left, float& top, float& right, float& bottom)
{
	//From goomba code
	left = x - MUSHROOM_BBOX_WIDTH / 2;
	top = y - MUSHROOM_BBOX_HEIGHT / 2;
	right = left + MUSHROOM_BBOX_WIDTH;
	bottom = top + MUSHROOM_BBOX_HEIGHT;
}

void CMushroom::OnNoCollision(DWORD dt)
{
	x += vx * dt;
	y += vy * dt;
};

void CMushroom::OnCollisionWith(LPCOLLISIONEVENT e)
{
	COVERAGE("Mushroom.Hit");
	if (!e->obj->IsBlocking()) return;
	if (dynamic_cast<CMushroom*>(e->obj)) return;

	if (e->ny != 0)
	{
		vy = 0;
	}
	else if (e->nx != 0)
	{
		vx = -vx;
	}
}

void CMushroom::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	if (!enable) return;
	vy += ay * dt;
	vx += ax * dt;
	if (state == MUSHROOM_STATE_DIE)
	{
		isDeleted = true;
		return;
	}
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}


void CMushroom::Render()
{
	if (!enable) return;
	int aniId = ID_ANI_MUSHROOM;
	if (isGreen) aniId = ID_ANI_MUSHROOM_GREEN;
	CAnimations::GetInstance()->Get(aniId)->Render(x, y);
	RenderBoundingBox();
}

void CMushroom::SetState(int state)
{
	CGameObject::SetState(state);
	switch (state)
	{
	case MUSHROOM_STATE_IDLE:
		vx = 0;
		vy = 0;
		ay = 0;
		break;
	case MUSHROOM_STATE_WALKING:
		vx = -MUSHROOM_WALKING_SPEED;
		break;
	case MUSHROOM_STATE_DIE:
		vx = 0;
		vy = 0;
		ay = 0;
		break;
	}
	
}

// Moved from CMario::OnCollisionWithMushroom.
void CMushroom::OnPickedUp(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.Mushroom");
	Delete();

	if (Player->GetLevel() == MARIO_LEVEL_SMALL)
	{
		Player->SetLevel(MARIO_LEVEL_BIG);
		CObjectPool::getInstance()->getEffect()->SetValue(Player->GetPositionX(), Player->GetPositionY(), EFFECT_TYPE_POINT, 1000);
	}
	else if (Player->GetLevel() == MARIO_LEVEL_RACCOON)
	{
		CObjectPool::getInstance()->getEffect()->SetValue(Player->GetPositionX(), Player->GetPositionY(), EFFECT_TYPE_1UP, 0);
	}
	Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
}
