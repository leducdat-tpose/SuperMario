#include "Coverage.h"
#include "Mario.h"
#include "FireBall.h"

CFireBall::CFireBall(float x, float y, float disX, float disY) :CGameObject(x, y)
{
	ax = 0;
	ay = 0;
	dynamicObject = 1;
	if (disX < 0 && disY > 0)
	{
		ax = -FIREBALL_SPEED;
		ay = FIREBALL_GRAVITY;
	}
	else if (disX > 0 && disY > 0)
	{
		ax = FIREBALL_SPEED;
		ay = FIREBALL_GRAVITY;
	}
	else if (disX < 0 && disY < 0)
	{
		ax = -FIREBALL_SPEED;
		ay = -FIREBALL_GRAVITY;
	}
	else if (disX > 0 && disY < 0)
	{
		ax = FIREBALL_SPEED;
		ay = -FIREBALL_GRAVITY;
	}
	disable_start = FGameClock::NowMs();
}

void CFireBall::GetBoundingBox(float& left, float& top, float& right, float& bottom)
{
	left = x - FIREBALL_BBOX_WIDTH / 2;
	top = y  - FIREBALL_BBOX_HEIGHT / 2;
	right = left + FIREBALL_BBOX_WIDTH;
	bottom = top + FIREBALL_BBOX_HEIGHT;
}

void CFireBall::OnNoCollision(DWORD dt)
{
	x += vx * dt;
	y += vy * dt;
};

void CFireBall::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	if (!enable) return;
	// TODO(Phase 2 movement): velocity is assigned from acceleration * dt, so it only matches the
	// original tuning because dt is always UGameEngine::FixedStepMs. Convert with the movement component.
	vy = ay * dt;
	vx = ax * dt;
	if (FGameClock::NowMs() - disable_start > FIREBALL_TIME_ENABLE)
	{
		Delete();
	}
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}

void CFireBall::Render()
{
	if (!enable) return;
	int aniId = ID_ANI_FIREBALL;
	CAnimations::GetInstance()->Get(aniId)->Render(x, y);
	RenderBoundingBox();
}

// Moved from CMario::OnCollisionWithFireBall.
void CFireBall::OnTouchedPlayer(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.FireBall");
	Player->DamagedMario();
}
