#include "Mario.h"
#include "Koopas.h"
#include "CheckFall.h"
#include "ItemFactory.h"
#include "World.h"
#include "Coverage.h"
#include "ObjectPool.h"
#include "PiranhaPlant.h"

CKoopas::CKoopas(float x, float y, bool specialAbility) :CGameObject(x, y)
{
	this->enable = true;
	this->specialAbility = specialAbility;
	this->ax = 0;
	this->ay = KOOPAS_GRAVITY;
	this->isFly = false;
	this->fly_start = -1;
	this->dirKicked = 1;
	this->comeback_start = -1;
	AddCheckFall();
	if (this->specialAbility == true) SetState(PARAKOOPAS_STATE_WALKING_LEFT);
	else if(this->specialAbility == false) SetState(KOOPAS_STATE_WALKING_LEFT);
}

void CKoopas::SetSpecialAbility(bool specialAbility) {
	this->specialAbility = specialAbility;
}

void CKoopas::GetBoundingBox(float& left, float& top, float& right, float& bottom)
{
	bool bInShell = (state == KOOPAS_STATE_HIDE || state == KOOPAS_STATE_HIDE_FLIP || state == KOOPAS_STATE_HIDE_MOVING);
	// int on purpose: the original code used integer division for the half size.
	int width = bInShell ? KOOPAS_HIDE_BBOX_WIDTH : KOOPAS_BBOX_WIDTH;
	int height = bInShell ? KOOPAS_HIDE_BBOX_HEIGHT : KOOPAS_BBOX_HEIGHT;
	left = x - width / 2;
	top = y - height / 2;
	right = left + width;
	bottom = top + height;
}

void CKoopas::OnNoCollision(DWORD dt)
{
	x += vx * dt;
	y += vy * dt;
}

void CKoopas::OnCollisionWith(LPCOLLISIONEVENT e)
{
	// Every koopa delivers shell hits; the targets only react while this koopa is a sliding shell.
	if (IDamageable* damageable = e->obj->AsDamageable())
		damageable->TakeDamage(MakeDamageEvent(EDamageType::Shell, this, e));
	if (!e->obj->IsBlocking()) return;
	if (dynamic_cast<CKoopas*>(e->obj)) return;
	if (e->ny < 0 && (state == PARAKOOPAS_STATE_FLY_LEFT|| state == PARAKOOPAS_STATE_FLY_RIGHT))
	{
		isFly = false;
		if (state == PARAKOOPAS_STATE_FLY_LEFT) SetState(PARAKOOPAS_STATE_WALKING_LEFT);
		else SetState(PARAKOOPAS_STATE_WALKING_RIGHT);
	}
	if (e->ny != 0)
	{
		vy = 0;
	}
	else if (e->nx != 0)
	{
		vx = -vx;
		if (state != KOOPAS_STATE_HIDE_MOVING && state != KOOPAS_STATE_HIDE && state != KOOPAS_STATE_HIDE_FLIP)
		{
			if (specialAbility == true)
			{
				if (vx > 0) SetState(PARAKOOPAS_STATE_WALKING_RIGHT);
				else SetState(PARAKOOPAS_STATE_WALKING_LEFT);
			}
			else {
				if (vx > 0) SetState(KOOPAS_STATE_WALKING_RIGHT);
				else SetState(KOOPAS_STATE_WALKING_LEFT);
			}
		}
	}

	
}

void CKoopas::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	if (!enable) return;
	vy += ay * dt;
	vx += ax * dt;
	if ((state == PARAKOOPAS_STATE_WALKING_RIGHT || state == PARAKOOPAS_STATE_WALKING_LEFT) && (FGameClock::NowMs() - fly_start > PARAKOOPAS_FLY_DELAY_TIME))
	{
		fly_start = 0;
		isFly = true;
		if (state == PARAKOOPAS_STATE_WALKING_LEFT)	SetState(PARAKOOPAS_STATE_FLY_LEFT);
		else SetState(PARAKOOPAS_STATE_FLY_RIGHT);
	}
	if ((state == KOOPAS_STATE_HIDE || state == KOOPAS_STATE_HIDE_FLIP || state == KOOPAS_STATE_HELD) && (FGameClock::NowMs() - comeback_start > KOOPAS_COMEBACK_TIME))
	{
		comeback_start = -1;
		SetState(KOOPAS_STATE_WALKING_LEFT);
		y -= (KOOPAS_BBOX_HEIGHT) / 2;
	}
	UpdateCheckFall();
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}

void CKoopas::Render()
{
	if (!enable) return;
	int aniId = KOOPAS_ANI_WALKING_LEFT;
	if (state == KOOPAS_STATE_WALKING_LEFT) {
		aniId = KOOPAS_ANI_WALKING_LEFT;
	}
	else if (state == KOOPAS_STATE_WALKING_RIGHT)
	{
		aniId = KOOPAS_ANI_WALKING_RIGHT;
	}
	else if (state == KOOPAS_STATE_HIDE || state == KOOPAS_STATE_HELD)
	{
		aniId = KOOPAS_ANI_HIDE;
	}
	else if (state == KOOPAS_STATE_HIDE_FLIP)
	{
		aniId = KOOPAS_ANI_HIDE_FLIP;
	}
	else if (state == KOOPAS_STATE_DIE)
	{
		aniId = KOOPAS_ANI_DIE;
	}
	else if (state == PARAKOOPAS_STATE_WALKING_LEFT)
	{
		aniId = PARAKOOPAS_ANI_WALKING_LEFT;
	}
	else if (state == PARAKOOPAS_STATE_WALKING_RIGHT)
	{
		aniId = PARAKOOPAS_ANI_WALKING_RIGHT;

	}
	else if (state == PARAKOOPAS_STATE_FLY_LEFT)
	{
		aniId = PARAKOOPAS_ANI_FLY_LEFT;
	}
	else if (state == PARAKOOPAS_STATE_FLY_RIGHT)
	{
		aniId = PARAKOOPAS_ANI_FLY_RIGHT;
	}
	else if (state == KOOPAS_STATE_HIDE_MOVING)
	{
		aniId = KOOPAS_ANI_HIDE_MOVING;
	}
	else if (specialAbility == true)
	{
		if (vx > 0)aniId = PARAKOOPAS_ANI_WALKING_RIGHT;
		else aniId = PARAKOOPAS_ANI_WALKING_LEFT;
	}
	else if(specialAbility == false)
	{
		if(vx > 0)aniId = KOOPAS_ANI_WALKING_RIGHT;
		else aniId = KOOPAS_ANI_WALKING_LEFT;
	}

	CAnimations::GetInstance()->Get(aniId)->Render(x, y);

	RenderBoundingBox();
}

void CKoopas::SetState(int state)
{
	CGameObject::SetState(state);
	if (state != KOOPAS_STATE_WALKING_LEFT && state != KOOPAS_STATE_WALKING_RIGHT)
		GetCheckFall()->SetEnabled(false);
	else GetCheckFall()->SetEnabled(true);
	ay = KOOPAS_GRAVITY;
	switch (state)
	{
	case KOOPAS_STATE_HIDE_MOVING:
	{
		vx = KOOPAS_WALKING_SPEED * 7 * dirKicked;
		y -= 2.0f;
		break;
	}
	case KOOPAS_STATE_HIDE:
	{
		y += (KOOPAS_BBOX_HEIGHT - KOOPAS_HIDE_BBOX_HEIGHT - 6)/2;
		comeback_start = FGameClock::NowMs();
		y -= 4.0f;
		vx = 0;
		vy = 0;
		break;
	}
	case KOOPAS_STATE_HIDE_FLIP:
	{
		y += (KOOPAS_BBOX_HEIGHT - KOOPAS_HIDE_BBOX_HEIGHT - 6) / 2;
		comeback_start = FGameClock::NowMs();
		y -= 4.0f;
		vx = 0;
		vy = 0;
		break;
	}
	case KOOPAS_STATE_WALKING_LEFT:
		vx = -KOOPAS_WALKING_SPEED;
		break;
	case KOOPAS_STATE_WALKING_RIGHT:
		vx = KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_WALKING_LEFT:
		fly_start = FGameClock::NowMs();
		vx = -KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_WALKING_RIGHT:
		fly_start = FGameClock::NowMs();
		vx = KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_FLY_LEFT:
		if (isFly)
		{
			vy = -PARAKOOPAS_FLY_SPEED;
			vx = vx * 3.3f;
		}
		break;
	case PARAKOOPAS_STATE_FLY_RIGHT:
		if (isFly)
		{
			vy = -PARAKOOPAS_FLY_SPEED;
			vx = vx * 3.3f;
		}
		break;
	case KOOPAS_STATE_HELD:
		ay = 0;
		break;
	}
}

ACheckFall* CKoopas::GetCheckFall() const
{
	UWorld* World = FItemFactory::GetPlayWorld();
	return World != nullptr ? World->ResolveAs<ACheckFall>(checkfall) : nullptr;
}

void CKoopas::AddCheckFall()
{
	checkfall = SpawnCheckFall(x + KOOPAS_BBOX_WIDTH/2 + 1.5f, y, 3.0f, KOOPAS_BBOX_HEIGHT);
	if (GetCheckFall() == nullptr) DebugOut(L"[ERROR] Can't spawn check fall from Koopas!");
}

void CKoopas::UpdateCheckFall()
{
	ACheckFall* sensor = GetCheckFall();
	if ((state == KOOPAS_STATE_WALKING_RIGHT || state == KOOPAS_STATE_WALKING_LEFT) && !sensor->IsEnabled())
	{
		sensor->SetY(this->y);
		sensor->SetEnabled(true);
	}
	if (!sensor->IsEnabled()) return;
	if(vx > 0)
		sensor->SetX(this->x + 13.0f);
	else 
		sensor->SetX(this->x - 13.0f);
	if (sensor->GetY() - this->y > 3.0f)
	{
		if (this->vx > 0)
			SetState(KOOPAS_STATE_WALKING_LEFT);
		else
			SetState(KOOPAS_STATE_WALKING_RIGHT);
		sensor->SetEnabled(false);
	}

}

// Moved from CMario::OnCollisionWithKoopas (stomp branch).
void CKoopas::OnStomped(CMario* Player, CCollisionEvent* e)
{
	COVERAGE("Mario.Koopas");
	if (this->GetState() == PARAKOOPAS_STATE_WALKING_RIGHT ||
		this->GetState() == PARAKOOPAS_STATE_WALKING_LEFT ||
		this->GetState() == PARAKOOPAS_STATE_FLY_LEFT ||
		this->GetState() == PARAKOOPAS_STATE_FLY_RIGHT)
	{
		COVERAGE("Mario.Koopas.StompWings");
		this->SetIsFly(false);
		this->SetSpecialAbility(false);
		this->SetState(KOOPAS_STATE_WALKING_LEFT);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else if ((this->GetState() != KOOPAS_STATE_HIDE && this->GetState() != KOOPAS_STATE_HIDE_FLIP) || this->GetState() == KOOPAS_STATE_HIDE_MOVING)
	{
		COVERAGE("Mario.Koopas.StompToShell");
		this->SetState(KOOPAS_STATE_HIDE);
		CObjectPool::getInstance()->getEffect()->SetValue(this->GetPositionX(), this->GetPositionY(), EFFECT_TYPE_POINT, 100);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else if (this->GetState() == KOOPAS_STATE_HIDE || this->GetState() == KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.StompKick");
		Player->SetState(MARIO_STATE_KICK);
		if (Player->GetFacing() > 0)this->SetDirKicked(1);
		else this->SetDirKicked(-1);
		this->SetState(KOOPAS_STATE_HIDE_MOVING);
	}
}

// Moved from CMario::OnCollisionWithKoopas (contact from the side or below).
void CKoopas::OnTouchedFromSide(CMario* Player, CCollisionEvent* e)
{
	COVERAGE("Mario.Koopas");
	if (Player->IsRunKeyHeld() && Player->GetLevel() != MARIO_LEVEL_RACCOON && (this->GetState() == KOOPAS_STATE_HIDE || this->GetState() == KOOPAS_STATE_HIDE_FLIP))
	{
		COVERAGE("Mario.Koopas.Hold");
		this->SetState(KOOPAS_STATE_HELD);
		Player->HoldShell(this);
		return;
	}
	//Mario interact with koopas when his hide
	if (this->GetState() == KOOPAS_STATE_HIDE || this->GetState() == KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.SideKick");
		Player->SetState(MARIO_STATE_KICK);
		if (Player->GetFacing() > 0)this->SetDirKicked(1);
		else this->SetDirKicked(-1);
		this->SetState(KOOPAS_STATE_HIDE_MOVING);
	}
	//Damage mario
	else if (this->GetState() != KOOPAS_STATE_HIDE && this->GetState() != KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.Damage");
		Player->DamagedMario();
	}
}

// Moved from CHitBox::OnCollisionWithKoopas (tail). A shell hitting a koopa did nothing.
void CKoopas::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type != EDamageType::Tail) return;
	COVERAGE("HitBox.Koopas");
	int koopasState = GetState();
	if (koopasState == KOOPAS_STATE_HIDE || koopasState == KOOPAS_STATE_HIDE_FLIP)
	{
		// A resting shell is knocked away in the direction of the swing.
		SetDirKicked(Damage.CauserDirection >= 0 ? 1 : -1);
		SetState(KOOPAS_STATE_HIDE_MOVING);
	}
	else
	{
		// Walking, flying or sliding: flip it onto its back.
		SetState(KOOPAS_STATE_HIDE_FLIP);
	}
}
