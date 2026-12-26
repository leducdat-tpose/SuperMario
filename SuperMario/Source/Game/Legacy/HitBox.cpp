#include "GameplayInterfaces.h"
#include "HitBox.h"
#include "Coverage.h"
#include "ObjectPool.h"
#include "PiranhaPlant.h"

void CHitBox::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	l = x - bboxWidth / 2;
	t = y - bboxHeight / 2;
	r = l + bboxWidth;
	b = t + bboxHeight;
}

void CHitBox::Render()
{
	if (!enable) return;
	RenderBoundingBox();
}

void CHitBox::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	//Code to make the Hit box move, then collide with others object(e.g: goomba, koopas, etc.)
	if (!enable) return;
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}

void CHitBox::OnNoCollision(DWORD dt)
{
	x += vx * dt;
	y += vy * dt;
};

void CHitBox::OnCollisionWith(LPCOLLISIONEVENT e)
{
	if (IDamageable* damageable = e->obj->AsDamageable())
		damageable->TakeDamage(MakeDamageEvent(EDamageType::Tail, this, e));
	SetEnable(false);
}

