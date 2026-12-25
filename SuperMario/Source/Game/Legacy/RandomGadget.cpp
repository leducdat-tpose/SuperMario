#include "ObjectPool.h"
#include "Mario.h"
#include "Coverage.h"
#include "RandomGadget.h"
#include "DataManager.h"
#include "Sprites.h"
#include <random>

CRandomGadget::CRandomGadget(float x, float y):CGameObject(x,y)
{
	isCollected = 0;
	ay = 0;
	delete_start = -1;
}
void CRandomGadget::Render()
{
	CAnimations::GetInstance()->Get(ID_ANI_RANDOMGADGET + isCollected)->Render(x, y);
	RenderBoundingBox();
}
void CRandomGadget::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	vy += ay * dt;
	if (isCollected != 0 && FGameClock::NowMs() - delete_start > RANDOMGADGET_EXIST_TIME)
	{
		this->Delete();
	}
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}
void CRandomGadget::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	l = x - RANDOMGADGET_BBOX_WIDTH / 2;
	t = y - RANDOMGADGET_BBOX_HEIGHT / 2;
	r = l + RANDOMGADGET_BBOX_WIDTH;
	b = t + RANDOMGADGET_BBOX_HEIGHT;
}
void CRandomGadget::OnNoCollision(DWORD dt)
{
	y += vy * dt;
}
void CRandomGadget::OnCollisionWith(LPCOLLISIONEVENT e)
{

}

void CRandomGadget::CollectGadget()
{
	if (isCollected != 0) return;
	/////////////////Random 1 to 3
	// Seeded from game time: varies between plays, but a scripted run (virtual clock) always gets
	// the same card. std::random_device made every run different.
	mt19937 generator((unsigned int)FGameClock::NowMs());
	uniform_int_distribution<int> distribution(1, 3);
	isCollected = distribution(generator) * 10;
	////////////////
	ay = RANDOMGADGET_GRAVITY;
	delete_start = FGameClock::NowMs();
	CDataManager::getInstance()->SetIsFinishStage(CGame::GetInstance()->GetCurrentScene()->GetId(), true);
	CDataManager::getInstance()->UpdateGadget(isCollected);
}

// Moved from CMario::OnCollisionWithRandomGadget.
void CRandomGadget::OnPickedUp(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.RandomGadget");
	CollectGadget();
	Player->FinishLevel();
}
