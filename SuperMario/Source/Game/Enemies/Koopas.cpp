#include "Koopas.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "CheckFall.h"
#include "Coverage.h"
#include "DebugIds.h"
#include "GameClock.h"
#include "ItemFactory.h"
#include "BoundingBoxDraw.h"
#include "PlayerCharacter.h"
#include "Effects.h"
#include "debug.h"
#include "RoleLookup.h"
#include "World.h"

AKoopas::AKoopas()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("Koopas");
	RenderLayer = ERenderLayer::Enemies;
	Accel = FVector2D(0.0f, KOOPAS_GRAVITY);
}

void AKoopas::Init(bool bInWings)
{
	bWings = bInWings;
	FVector2D Location = GetActorLocation();
	CheckFall = SpawnCheckFall(Location.X + KOOPAS_BBOX_WIDTH / 2 + 1.5f, Location.Y, 3.0f, KOOPAS_BBOX_HEIGHT);
	if (GetCheckFall() == nullptr) DebugOut(L"[ERROR] Can't spawn check fall from Koopas!");
	// The legacy koopa entered the scene list after its checkfall: take that place in the order.
	SetOrderKey(FDebugIds::OrderKeyAfterLastId());
	if (bWings) SetState(PARAKOOPAS_STATE_WALKING_LEFT);
	else SetState(KOOPAS_STATE_WALKING_LEFT);
}

ACheckFall* AKoopas::GetCheckFall() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<ACheckFall>(CheckFall) : nullptr;
}

void AKoopas::UpdateBoxSize()
{
	bool bInShell = (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP || State == KOOPAS_STATE_HIDE_MOVING);
	Box->BoxSize = bInShell ? FVector2D(KOOPAS_HIDE_BBOX_WIDTH, KOOPAS_HIDE_BBOX_HEIGHT) : FVector2D(KOOPAS_BBOX_WIDTH, KOOPAS_BBOX_HEIGHT);
}

void AKoopas::Tick(float DeltaMs)
{
	IntegrateVelocity(DeltaMs);
	if ((State == PARAKOOPAS_STATE_WALKING_RIGHT || State == PARAKOOPAS_STATE_WALKING_LEFT) && (FGameClock::NowMs() - FlyStartMs > PARAKOOPAS_FLY_DELAY_TIME))
	{
		FlyStartMs = 0;
		bFlying = true;
		if (State == PARAKOOPAS_STATE_WALKING_LEFT) SetState(PARAKOOPAS_STATE_FLY_LEFT);
		else SetState(PARAKOOPAS_STATE_FLY_RIGHT);
	}
	if ((State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP || State == KOOPAS_STATE_HELD) && (FGameClock::NowMs() - ComebackStartMs > KOOPAS_COMEBACK_TIME))
	{
		ComebackStartMs = (unsigned long long)-1;
		SetState(KOOPAS_STATE_WALKING_LEFT);
		FVector2D Location = GetActorLocation();
		Location.Y -= (KOOPAS_BBOX_HEIGHT) / 2;
		SetActorLocation(Location);
	}
	UpdateCheckFall();
	MoveAndCollide(DeltaMs);
}

void AKoopas::OnCollisionHit(const FHitResult& Hit)
{
	// Every koopa delivers shell hits; the targets only react while this koopa is a sliding shell.
	if (IDamageable* Damageable = FindRole<IDamageable>(Hit.Other))
	{
		FDamageEvent Damage;
		Damage.Type = EDamageType::Shell;
		Damage.CauserState = State;
		FVector2D Location = GetActorLocation();
		Damage.CauserX = Location.X;
		Damage.CauserY = Location.Y;
		Damage.CauserDirection = 1;	// legacy nx: never changed for a koopa
		Damage.NormalX = Hit.NormalX;
		Damage.NormalY = Hit.NormalY;
		Damageable->TakeDamage(Damage);
	}
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsBoxOf<AKoopas>(Hit.Other)) return;
	if (Hit.NormalY < 0 && (State == PARAKOOPAS_STATE_FLY_LEFT || State == PARAKOOPAS_STATE_FLY_RIGHT))
	{
		bFlying = false;
		if (State == PARAKOOPAS_STATE_FLY_LEFT) SetState(PARAKOOPAS_STATE_WALKING_LEFT);
		else SetState(PARAKOOPAS_STATE_WALKING_RIGHT);
	}
	FVector2D& V = Velocity();
	if (Hit.NormalY != 0)
	{
		V.Y = 0;
	}
	else if (Hit.NormalX != 0)
	{
		V.X = -V.X;
		if (State != KOOPAS_STATE_HIDE_MOVING && State != KOOPAS_STATE_HIDE && State != KOOPAS_STATE_HIDE_FLIP)
		{
			if (bWings)
			{
				if (V.X > 0) SetState(PARAKOOPAS_STATE_WALKING_RIGHT);
				else SetState(PARAKOOPAS_STATE_WALKING_LEFT);
			}
			else
			{
				if (V.X > 0) SetState(KOOPAS_STATE_WALKING_RIGHT);
				else SetState(KOOPAS_STATE_WALKING_LEFT);
			}
		}
	}
}

void AKoopas::Render() const
{
	const char* AniId = "WalkingLeft";
	if (State == KOOPAS_STATE_WALKING_LEFT) AniId = "WalkingLeft";
	else if (State == KOOPAS_STATE_WALKING_RIGHT) AniId = "WalkingRight";
	else if (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HELD) AniId = "Hide";
	else if (State == KOOPAS_STATE_HIDE_FLIP) AniId = "HideFlip";
	else if (State == KOOPAS_STATE_DIE) AniId = "Die";	// no such flipbook (nor legacy animation): draws nothing
	else if (State == PARAKOOPAS_STATE_WALKING_LEFT) AniId = "ParakoopasWalkingLeft";
	else if (State == PARAKOOPAS_STATE_WALKING_RIGHT) AniId = "ParakoopasWalkingRight";
	else if (State == PARAKOOPAS_STATE_FLY_LEFT) AniId = "ParakoopasFlyLeft";
	else if (State == PARAKOOPAS_STATE_FLY_RIGHT) AniId = "ParakoopasFlyRight";
	else if (State == KOOPAS_STATE_HIDE_MOVING) AniId = "HideMoving";
	else if (bWings) AniId = Velocity().X > 0 ? "ParakoopasWalkingRight" : "ParakoopasWalkingLeft";
	else AniId = Velocity().X > 0 ? "WalkingRight" : "WalkingLeft";
	FVector2D Location = GetActorLocation();
	{ Sprite->Play(AniId); Sprite->RenderAt(Location.X, Location.Y); }
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

void AKoopas::SetState(int InState)
{
	State = InState;
	if (ACheckFall* Sensor = GetCheckFall())
	{
		if (State != KOOPAS_STATE_WALKING_LEFT && State != KOOPAS_STATE_WALKING_RIGHT) Sensor->SetEnabled(false);
		else Sensor->SetEnabled(true);
	}
	Accel.Y = KOOPAS_GRAVITY;
	FVector2D& V = Velocity();
	FVector2D Location = GetActorLocation();
	switch (State)
	{
	case KOOPAS_STATE_HIDE_MOVING:
		V.X = KOOPAS_WALKING_SPEED * 7 * DirKicked;
		Location.Y -= 2.0f;
		break;
	case KOOPAS_STATE_HIDE:
	case KOOPAS_STATE_HIDE_FLIP:
		Location.Y += (KOOPAS_BBOX_HEIGHT - KOOPAS_HIDE_BBOX_HEIGHT - 6) / 2;
		ComebackStartMs = FGameClock::NowMs();
		Location.Y -= 4.0f;
		V.X = 0;
		V.Y = 0;
		break;
	case KOOPAS_STATE_WALKING_LEFT:
		V.X = -KOOPAS_WALKING_SPEED;
		break;
	case KOOPAS_STATE_WALKING_RIGHT:
		V.X = KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_WALKING_LEFT:
		FlyStartMs = FGameClock::NowMs();
		V.X = -KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_WALKING_RIGHT:
		FlyStartMs = FGameClock::NowMs();
		V.X = KOOPAS_WALKING_SPEED;
		break;
	case PARAKOOPAS_STATE_FLY_LEFT:
	case PARAKOOPAS_STATE_FLY_RIGHT:
		if (bFlying)
		{
			V.Y = -PARAKOOPAS_FLY_SPEED;
			V.X = V.X * 3.3f;
		}
		break;
	case KOOPAS_STATE_HELD:
		Accel.Y = 0;
		break;
	}
	SetActorLocation(Location);
	UpdateBoxSize();
}

void AKoopas::UpdateCheckFall()
{
	ACheckFall* Sensor = GetCheckFall();
	if (Sensor == nullptr) return;
	FVector2D Location = GetActorLocation();
	if ((State == KOOPAS_STATE_WALKING_RIGHT || State == KOOPAS_STATE_WALKING_LEFT) && !Sensor->IsEnabled())
	{
		Sensor->SetY(Location.Y);
		Sensor->SetEnabled(true);
	}
	if (!Sensor->IsEnabled()) return;
	if (Velocity().X > 0) Sensor->SetX(Location.X + 13.0f);
	else Sensor->SetX(Location.X - 13.0f);
	if (Sensor->GetY() - Location.Y > 3.0f)
	{
		if (Velocity().X > 0) SetState(KOOPAS_STATE_WALKING_LEFT);
		else SetState(KOOPAS_STATE_WALKING_RIGHT);
		Sensor->SetEnabled(false);
	}
}

// Moved from CMario::OnCollisionWithKoopas (stomp branch), by way of CKoopas.
void AKoopas::OnStomped(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Koopas");
	if (State == PARAKOOPAS_STATE_WALKING_RIGHT ||
		State == PARAKOOPAS_STATE_WALKING_LEFT ||
		State == PARAKOOPAS_STATE_FLY_LEFT ||
		State == PARAKOOPAS_STATE_FLY_RIGHT)
	{
		COVERAGE("Mario.Koopas.StompWings");
		bFlying = false;
		bWings = false;
		SetState(KOOPAS_STATE_WALKING_LEFT);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else if ((State != KOOPAS_STATE_HIDE && State != KOOPAS_STATE_HIDE_FLIP) || State == KOOPAS_STATE_HIDE_MOVING)
	{
		COVERAGE("Mario.Koopas.StompToShell");
		SetState(KOOPAS_STATE_HIDE);
		FVector2D Location = GetActorLocation();
		FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
		Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	}
	else if (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.StompKick");
		Player->StartKick();
		DirKicked = Player->GetFacing() > 0 ? 1 : -1;
		SetState(KOOPAS_STATE_HIDE_MOVING);
	}
}

// Moved from CMario::OnCollisionWithKoopas (contact from the side or below), by way of CKoopas.
void AKoopas::OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Koopas");
	if (Player->IsRunKeyHeld() && Player->GetLevel() != MARIO_LEVEL_RACCOON && (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP))
	{
		COVERAGE("Mario.Koopas.Hold");
		SetState(KOOPAS_STATE_HELD);
		Player->HoldShell(GetHandle());
		return;
	}
	if (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.SideKick");
		Player->StartKick();
		DirKicked = Player->GetFacing() > 0 ? 1 : -1;
		SetState(KOOPAS_STATE_HIDE_MOVING);
	}
	else if (State != KOOPAS_STATE_HIDE && State != KOOPAS_STATE_HIDE_FLIP)
	{
		COVERAGE("Mario.Koopas.Damage");
		Player->DamagedMario();
	}
}

// Moved from CHitBox::OnCollisionWithKoopas (tail), by way of CKoopas. A shell hitting a koopa did nothing.
void AKoopas::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type != EDamageType::Tail) return;
	COVERAGE("HitBox.Koopas");
	if (State == KOOPAS_STATE_HIDE || State == KOOPAS_STATE_HIDE_FLIP)
	{
		// A resting shell is knocked away in the direction of the swing.
		DirKicked = Damage.CauserDirection >= 0 ? 1 : -1;
		SetState(KOOPAS_STATE_HIDE_MOVING);
	}
	else
	{
		// Walking, flying or sliding: flip it onto its back.
		SetState(KOOPAS_STATE_HIDE_FLIP);
	}
}
