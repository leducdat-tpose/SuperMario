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
	if (dynamic_cast<CGoomba*>(e->obj))
		OnCollisionWithGoomba(e);
	else if (dynamic_cast<CKoopas*>(e->obj))
		OnCollisionWithKoopas(e);
	else if (dynamic_cast<CPiranhaPlant*>(e->obj))
		OnCollisionWithPiranhaPlant(e);
	else if (dynamic_cast<CBrick*>(e->obj))
		OnCollisionWithBrick(e);
	SetEnable(false);
}

void CHitBox::OnCollisionWithGoomba(LPCOLLISIONEVENT e)
{
	COVERAGE("HitBox.Goomba");
	CGoomba* goomba = dynamic_cast<CGoomba*>(e->obj);
	if (goomba->GetState() != GOOMBA_STATE_DIE)
	{
		float goombaX, goombaY;
		goomba->GetPosition(goombaX, goombaY);
		CObjectPool::getInstance()->getEffect()->SetValue(goombaX, goombaY, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
		CObjectPool::getInstance()->getEffect()->SetValue(goombaX, goombaY, EFFECT_TYPE_POINT, 100);
		goomba->SetDieFlip(true);
		goomba->SetState(GOOMBA_STATE_DIE);
	}
}
void CHitBox::OnCollisionWithKoopas(LPCOLLISIONEVENT e)
{
	COVERAGE("HitBox.Koopas");
	CKoopas* koopas = dynamic_cast<CKoopas*>(e->obj);
	int koopasState = koopas->GetState();
	if (koopasState == KOOPAS_STATE_HIDE || koopasState == KOOPAS_STATE_HIDE_FLIP)
	{
		// A resting shell is knocked away in the direction of the swing.
		koopas->SetDirKicked(nx >= 0 ? 1 : -1);
		koopas->SetState(KOOPAS_STATE_HIDE_MOVING);
	}
	else
	{
		// Walking, flying or sliding: flip it onto its back.
		koopas->SetState(KOOPAS_STATE_HIDE_FLIP);
	}
}
void CHitBox::OnCollisionWithBrick(LPCOLLISIONEVENT e)
{
	COVERAGE("HitBox.Brick");
	CBrick* brick = dynamic_cast<CBrick*>(e->obj);
	if (brick->GetType() != TYPE_GOLD_BRICK) return;
	brick->Delete();
}
void CHitBox::OnCollisionWithPiranhaPlant(LPCOLLISIONEVENT e)
{
	COVERAGE("HitBox.PiranhaPlant");
	CPiranhaPlant* piranha = dynamic_cast<CPiranhaPlant*>(e->obj);
	float piranhaPosX, piranhaPosY;
	piranha->GetPosition(piranhaPosX, piranhaPosY);
	piranha->Delete();
	CObjectPool::getInstance()->getEffect()->SetValue(piranhaPosX, piranhaPosY, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
	CObjectPool::getInstance()->getEffect()->SetValue(piranhaPosX, piranhaPosY, EFFECT_TYPE_POINT, 100);
}