#include "Mario.h"
#include "Koopas.h"
#include "Coverage.h"
#include "LuckyBox.h"

void CLuckyBox::Render()
{
	int aniId = ID_ANI_LUCKYBOX;
	if (isCollected)
	{
		aniId = ID_ANI_LUCKYBOX_COLLECTED;
	}
	CAnimations::GetInstance()->Get(aniId)->Render(x, y);
	//RenderBoundingBox();
}

void CLuckyBox::OnNoCollision(DWORD dt)
{
	y += vy * dt;
}

void CLuckyBox::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	vy += ay * dt;
	if ((state == LUCKYBOX_STATE_DEFLECT) && (FGameClock::NowMs() - fall_start > 100) && (y - initY >= 0))
	{
		SetState(LUCKYBOX_STATE_NORMAL);
	}
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}


void CLuckyBox::SetState(int state)
{
	CGameObject::SetState(state);
	switch (state)
	{
	case LUCKYBOX_STATE_NORMAL:
		ay = 0;
		vy = 0;
		break;
	case LUCKYBOX_STATE_DEFLECT:
		ay = LUCKYBOX_DEFLECT_GRAVITY;
		vy = -LUCKYBOX_DEFLECT_SPEED;
		fall_start = FGameClock::NowMs();
		break;
	}
}

void CLuckyBox::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	l = x - LUCKYBOX_BBOX_WIDTH / 2;
	t = y - LUCKYBOX_BBOX_HEIGHT / 2;
	r = l + LUCKYBOX_BBOX_WIDTH;
	b = t + LUCKYBOX_BBOX_HEIGHT;
}
void CLuckyBox::SetIsCollected(bool isCollected) {
	this->isCollected = isCollected;
}

void CLuckyBox::Bump()
{
	SetState(LUCKYBOX_STATE_DEFLECT);
}

void CLuckyBox::SpawnObject()
{
	COVERAGE("LuckyBox.Spawn");
	switch (objectSpawned)
	{
	case OBJECT_TYPE_COIN:
	{
		LPGAMEOBJECT coin = new CCoin(x, y - 16, true);
		CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
		if (playScene != nullptr)
		{
			playScene->AddObject(coin);
		}
		else {
			DebugOut(L"[ERROR] Can't spawn coin in LuckyBox\n");
		}
		break;
	}
	case OBJECT_TYPE_MUSHROOM:
	{
		LPGAMEOBJECT mushroom = new CMushroom(x, y - 24);
		CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
		if (playScene != nullptr)
		{
			playScene->AddObject(mushroom);
		}
		else {
			DebugOut(L"[ERROR] Can't spawn mushroom in LuckyBox\n");
		}
		break;
	}
	case OBJECT_TYPE_MUSHROOM_GREEN:
	{
		LPGAMEOBJECT mushroom = new CMushroom(x, y - 16, true);
		CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
		if (playScene != nullptr)
		{
			playScene->AddObject(mushroom);
		}
		else {
			DebugOut(L"[ERROR] Can't spawn mushroom in LuckyBox\n");
		}
		break;
	}
	case OBJECT_TYPE_SUPERLEAF:
	{
		LPGAMEOBJECT superleaf = new CSuperLeaf(x, y - 16);
		CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
		if (playScene != nullptr)
		{
			playScene->AddObject(superleaf);
		}
		else {
			DebugOut(L"[ERROR] Can't spawn superleaf in LuckyBox\n");
		}
		break;
	}
	}
}

// Moved from CKoopas::OnCollisionWithLuckyBox (shell, only while sliding). The tail did nothing.
void CLuckyBox::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type != EDamageType::Shell) return;
	COVERAGE("Koopas.LuckyBox");
	if (Damage.Causer->GetState() == KOOPAS_STATE_HIDE_MOVING)
	{
		Bump();
		if (!GetIsCollected())
		{
			CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
			if (playScene == nullptr)
			{
				DebugOut(L"[ERROR] Collect coin in Koopas\n");
				return;
			}
			CMario* mario = (CMario*)((LPPLAYSCENE)CGame::GetInstance()->GetCurrentScene())->GetPlayer();
			switch (GetTypeObjectSpawned())
			{
			case OBJECT_TYPE_COIN:
				mario->CollectCoin();
				break;
			default:
				if (mario->GetLevel() == MARIO_LEVEL_SMALL || mario->GetLevel() == MARIO_LEVEL_RACCOON)
					SetTypeObjectSpawned(OBJECT_TYPE_MUSHROOM);
				else
				{
					SetTypeObjectSpawned(OBJECT_TYPE_SUPERLEAF);
				}
				break;
			}
			SetIsCollected(true);
			SpawnObject();
		}
	}
}

// Moved from CMario::OnCollisionWithLuckybox: the player hits the box from below.
void CLuckyBox::OnBumpedByPlayer(CMario* Player, CCollisionEvent* Event)
{
	if (Event->ny <= 0) return;
	Bump();
	if (!GetIsCollected())
	{
		COVERAGE("Mario.Luckybox.Open");
		switch (GetTypeObjectSpawned())
		{
		case OBJECT_TYPE_COIN:
			Player->CollectCoin();
			break;
		default:
			if (Player->GetLevel() == MARIO_LEVEL_SMALL)
				SetTypeObjectSpawned(OBJECT_TYPE_MUSHROOM);
			else if (Player->GetLevel() == MARIO_LEVEL_BIG)
			{
				SetTypeObjectSpawned(OBJECT_TYPE_SUPERLEAF);
			}
			else if (Player->GetLevel() == MARIO_LEVEL_RACCOON)
			{
				SetTypeObjectSpawned(OBJECT_TYPE_MUSHROOM_GREEN);
			}
			break;
		}
		SetIsCollected(true);
		SpawnObject();
	}
}
