#include "Mario.h"
#include "Coverage.h"
#include "Coin.h"
#include "ObjectPool.h"
#include "DataManager.h"

CCoin::CCoin(float x, float y, bool fromLuckyBox) : CGameObject(x, y)
{
	this->fromLuckyBox = fromLuckyBox;
	this->ax = 0;
	if (fromLuckyBox)
	{
		this->ay = -COIN_GRAVITY;
		fly_start = FGameClock::NowMs();
	}
	else {
		this->ay = 0;
		this->fly_start = -1;
	}
}

void CCoin::Render()
{
	if (bCollected) return;
	CAnimations* animations = CAnimations::GetInstance();
	animations->Get(ID_ANI_COIN)->Render(x, y);

	//RenderBoundingBox();
}

void CCoin::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	l = x - COIN_BBOX_WIDTH / 2;
	t = y - COIN_BBOX_HEIGHT / 2;
	r = l + COIN_BBOX_WIDTH;
	b = t + COIN_BBOX_HEIGHT;
}

void CCoin::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	if (bCollected) return;
	// TODO(Phase 2 movement): velocity is assigned from acceleration * dt, so it only matches the
	// original tuning because dt is always UGameEngine::FixedStepMs. Convert with the movement component.
	vy = ay * dt;
	vx = ax * dt;
	if (FGameClock::NowMs() - fly_start > TIME_FLY_UP && fromLuckyBox)
	{
		ay = COIN_GRAVITY;
		fly_start = -1;
	}
	CCollision::GetInstance()->Process(this, dt, coObjects);
}

void CCoin::OnNoCollision(DWORD dt)
{
	x += vx * dt;
	y += vy * dt;
}

void CCoin::OnCollisionWith(LPCOLLISIONEVENT e)
{
	COVERAGE("Coin.Hit");
	// The lucky box is the only IBumpable: a coin from a box vanishes when it falls back onto one.
	if (e->obj->AsBumpable() != nullptr)
		OnCollisionWithLuckybox(e);
}
void CCoin::OnCollisionWithLuckybox(LPCOLLISIONEVENT e)
{
	COVERAGE("Coin.Luckybox");
	if (e->ny < 0)
	{
		CObjectPool::getInstance()->getEffect()->SetValue(this->x, this->y, EFFECT_TYPE_POINT, 100);
		this->Delete();
	}
}

// Moved from CMario::OnCollisionWithCoin.
void CCoin::OnPickedUp(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.Coin");
	Delete();
	Player->CollectCoin();
}
