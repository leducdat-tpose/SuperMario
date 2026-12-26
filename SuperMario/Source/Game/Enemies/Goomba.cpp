#include "Goomba.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "Koopas.h"
#include "LegacyDraw.h"
#include "Mario.h"
#include "ObjectPool.h"
#include "World.h"

AGoomba::AGoomba()
{
	RenderLayer = ERenderLayer::Enemies;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->bBlocking = false;
	Box->AttachTo(GetRootComponent());
}

void AGoomba::Init(bool bInWings)
{
	bWings = bInWings;
	if (bWings)
	{
		Velocity().X = -1;	// the legacy "init" marker read by SetState(PARAGOOMBA_STATE_WALKING)
		SetState(PARAGOOMBA_STATE_WALKING);
	}
	else SetState(GOOMBA_STATE_WALKING);
}

FVector2D& AGoomba::Velocity() { return Box->Velocity; }
FVector2D AGoomba::GetDebugVelocity() const { return Box->Velocity; }
void AGoomba::SetDebugVelocity(const FVector2D& InVelocity) { Box->Velocity = InVelocity; }
FVector2D AGoomba::GetCollisionVelocity() const { return Box->Velocity; }
FBox2D AGoomba::GetCollisionBox() const { return Box->GetCollisionBox(); }
const ICollider* AGoomba::GetSelfCollider() const { return Box; }

void AGoomba::UpdateBoxSize()
{
	switch (State)
	{
	case GOOMBA_STATE_DIE: Box->BoxSize = FVector2D(GOOMBA_BBOX_WIDTH, GOOMBA_BBOX_HEIGHT_DIE); break;
	case GOOMBA_STATE_WALKING: Box->BoxSize = FVector2D(GOOMBA_BBOX_WIDTH, GOOMBA_BBOX_HEIGHT); break;
	case PARAGOOMBA_STATE_WALKING: Box->BoxSize = FVector2D(PARAGOOMBA_BBOX_WIDTH, PARAGOOMBA_BBOX_HEIGHT); break;
	case PARAGOOMBA_STATE_FLY: Box->BoxSize = FVector2D(PARAGOOMBA_BBOX_WIDTH_FLY, PARAGOOMBA_BBOX_HEIGHT_FLY); break;
	}
}

void AGoomba::Tick(float DeltaMs)
{
	FVector2D& V = Velocity();
	V.Y += Accel.Y * DeltaMs;
	V.X += Accel.X * DeltaMs;

	if (State == GOOMBA_STATE_DIE && FGameClock::NowMs() - DieStartMs > GOOMBA_DIE_TIMEOUT)
	{
		Destroy();
		return;
	}
	if (State == PARAGOOMBA_STATE_WALKING && FGameClock::NowMs() - FlyStartMs > PARAGOOMBA_FLY_DELAY_TIME)
	{
		COVERAGE("Goomba.ParaFly");
		FlyStartMs = (unsigned long long)-1;
		bFlying = true;
		SetState(PARAGOOMBA_STATE_FLY);
	}
	std::vector<ICollider*> Targets;
	GetWorld()->GatherColliders(Targets);
	FCollisionSystem::Process(*this, DeltaMs, Targets);
}

void AGoomba::OnNoCollision(float DeltaMs)
{
	FVector2D Location = GetActorLocation();
	Location.X += Velocity().X * DeltaMs;
	Location.Y += Velocity().Y * DeltaMs;
	SetActorLocation(Location);
}

static bool IsGoomba(const ICollider* Other)
{
	const UBoxComponent* OtherBox = dynamic_cast<const UBoxComponent*>(Other);
	return OtherBox != nullptr && dynamic_cast<AGoomba*>(OtherBox->GetOwner()) != nullptr;
}

void AGoomba::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("Goomba.Hit");
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsGoomba(Hit.Other)) return;
	if (Hit.NormalY < 0 && State == PARAGOOMBA_STATE_FLY)
	{
		COVERAGE("Goomba.ParaLand");
		bFlying = false;
		SetState(PARAGOOMBA_STATE_WALKING);
	}

	FVector2D& V = Velocity();
	if (Hit.NormalY != 0) V.Y = 0;
	else if (Hit.NormalX != 0) V.X = -V.X;
}

void AGoomba::Render() const
{
	int AniId = ID_ANI_GOOMBA_WALKING;
	if (State == PARAGOOMBA_STATE_WALKING) AniId = ID_ANI_PARAGOOMBA_WALKING;
	else if (State == PARAGOOMBA_STATE_FLY) AniId = ID_ANI_PARAGOOMBA_FLY;
	if (State == GOOMBA_STATE_DIE) AniId = bDieFlip ? ID_ANI_GOOMBA_DIE_FLIP : ID_ANI_GOOMBA_DIE;
	FVector2D Location = GetActorLocation();
	CAnimations::GetInstance()->Get(AniId)->Render(Location.X, Location.Y);
	DrawLegacyBoundingBox(Location, Box->GetCollisionBox());
}

void AGoomba::SetState(int InState)
{
	State = InState;
	FVector2D& V = Velocity();
	FVector2D Location = GetActorLocation();
	switch (State)
	{
	case GOOMBA_STATE_DIE:
		DieStartMs = FGameClock::NowMs();
		if (!bDieFlip)
		{
			Location.Y += (GOOMBA_BBOX_HEIGHT - GOOMBA_BBOX_HEIGHT_DIE) / 2;
			V.X = 0;
			V.Y = 0;
			Accel.Y = 0;
			break;
		}
		V.Y = -GOOMBA_DIE_DEFLECT_SPEED;
		V.X = 0;
		bCollidable = false;
		break;
	case GOOMBA_STATE_WALKING:
		V.X = -GOOMBA_WALKING_SPEED;
		break;
	case PARAGOOMBA_STATE_WALKING:
		FlyStartMs = FGameClock::NowMs();
		if (V.X == -1 || Facing <= 0) V.X = -GOOMBA_WALKING_SPEED;
		else V.X = GOOMBA_WALKING_SPEED;
		break;
	case PARAGOOMBA_STATE_FLY:
		Location.Y -= (PARAGOOMBA_BBOX_HEIGHT_FLY - PARAGOOMBA_BBOX_HEIGHT + 2) / 2;
		if (bFlying)
		{
			V.Y = -PARAGOOMBA_FLY_SPEED;
			V.X = V.X * 3.3f;
		}
		break;
	}
	SetActorLocation(Location);
	UpdateBoxSize();
}

void AGoomba::Die(bool bFlip)
{
	bDieFlip = bFlip;
	SetState(GOOMBA_STATE_DIE);
}

// Moved from CMario::OnCollisionWithGoomba (stomp branch), by way of CGoomba.
void AGoomba::OnStomped(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.Goomba");
	if (State == PARAGOOMBA_STATE_WALKING || State == PARAGOOMBA_STATE_FLY)
	{
		COVERAGE("Mario.Goomba.StompWings");
		bWings = false;
		SetState(GOOMBA_STATE_WALKING);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else if (State != GOOMBA_STATE_DIE)
	{
		COVERAGE("Mario.Goomba.Stomp");
		FVector2D Location = GetActorLocation();
		CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
		SetState(GOOMBA_STATE_DIE);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else COVERAGE("Mario.Goomba.StompDying");	// already squashed: no bounce, no points
}

// Moved from CMario::OnCollisionWithGoomba (contact from the side or below).
void AGoomba::OnTouchedFromSide(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.Goomba");
	if (State != GOOMBA_STATE_DIE)
	{
		COVERAGE("Mario.Goomba.Damage");
		Player->DamagedMario();
	}
}

// Moved from CHitBox::OnCollisionWithGoomba (tail) and CKoopas::OnCollisionWithGoomba (shell).
void AGoomba::TakeDamage(const FDamageEvent& Damage)
{
	FVector2D Location = GetActorLocation();
	if (Damage.Type == EDamageType::Tail)
	{
		COVERAGE("HitBox.Goomba");
		if (State != GOOMBA_STATE_DIE)
		{
			CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
			CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
			Die(true);
		}
		else COVERAGE("HitBox.Goomba.Dead");
	}
	else if (Damage.Type == EDamageType::Shell)
	{
		COVERAGE("Koopas.Goomba");
		if (Damage.Causer->GetState() == KOOPAS_STATE_HIDE_MOVING)
		{
			if (State == PARAGOOMBA_STATE_WALKING || State == PARAGOOMBA_STATE_FLY)
			{
				COVERAGE("Koopas.Goomba.Wings");
				bWings = false;
				SetState(GOOMBA_STATE_WALKING);
			}
			else if (State != GOOMBA_STATE_DIE)
			{
				CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
				CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
				Die(true);
			}
		}
	}
}
