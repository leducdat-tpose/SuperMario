#include "Mario.h"

#include <cmath>

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "DataManager.h"
#include "Define.h"
#include "Effects.h"
#include "Game.h"
#include "HitBox.h"
#include "LegacyDraw.h"
#include "Log.h"
#include "ObjectPool.h"
#include "RoleLookup.h"
#include "World.h"
#include "debug.h"

AMario::AMario()
{
	RenderLayer = ERenderLayer::Player;
	// The legacy player was updated every step (the 300 px range is measured from it anyway).
	bAlwaysTick = true;
	Accel.Y = MARIO_GRAVITY;
	Box->BlockingQuery = [this]() { return State != MARIO_STATE_DIE && Untouchable == 0; };
	UpdateBoxSize();
}

void AMario::Init(bool bInIntro) { SetInIntroScene(bInIntro); }

// The legacy GetBoundingBox (integer half sizes; UBoxComponent rounds the same way).
void AMario::UpdateBoxSize()
{
	if (Level == MARIO_LEVEL_BIG || Level == MARIO_LEVEL_RACCOON)
	{
		if (bSitting) Box->BoxSize = FVector2D(MARIO_BIG_SITTING_BBOX_WIDTH, MARIO_BIG_SITTING_BBOX_HEIGHT);
		else Box->BoxSize = FVector2D(MARIO_BIG_BBOX_WIDTH, MARIO_BIG_BBOX_HEIGHT);
	}
	else Box->BoxSize = FVector2D(MARIO_SMALL_BBOX_WIDTH, MARIO_SMALL_BBOX_HEIGHT);
	// No collision while the power-up transform animation plays (legacy IsCollisionEnabled).
	Box->bCollisionEnabled = !bInTransform;
}

void AMario::Tick(float DeltaMs)
{
	// After dying, go back to the world map once the death animation had its time.
	if (State == MARIO_STATE_DIE && SwitchSceneStartMs != (ULONGLONG)-1
		&& FGameClock::NowMs() - SwitchSceneStartMs > MARIO_SWITCH_SCENE_OVERWORLD_TIME)
	{
		SwitchSceneStartMs = (ULONGLONG)-1;
		CGame::GetInstance()->InitiateSwitchScene(SCENE_INTRO);
	}
	if (bInTransform)
	{
		Velocity() = FVector2D(0, 0);
		int TransformTime = 0;
		if (TransformSmallToBig != 0) TransformTime = MARIO_TRANSFORM_TIME;
		else TransformTime = MARIO_TRANSFORM_RACCOON_TIME;
		if (FGameClock::NowMs() - TransformStartMs > TransformTime)
		{
			bInTransform = false;
			UpdateBoxSize();
			// Big to small: the small box sits on the ground the big one stood on.
			if (TransformSmallToBig == -1) MoveBy(0, (MARIO_BIG_BBOX_HEIGHT - MARIO_SMALL_BBOX_HEIGHT) / 2);
			TransformSmallToBig = 0;
		}
	}
	else
	{
		IntegrateVelocity(DeltaMs);
		MarioDecelerate();
		// fabsf: the legacy abs(vx) was the float overload (MSVC <cmath>), never the int one.
		if (fabsf(Velocity().X) > fabsf(MaxVx)) Velocity().X = MaxVx;
		CheckingNextToWall();
		// Drop a held shell that is gone instead of using a stale reference.
		if (HeldKoopas.IsSet() && GetHeldKoopas() == nullptr) HeldKoopas = FActorHandle();
		if (GetHeldKoopas() != nullptr) HoldKoopas();
		// Reset untouchable once its time has passed.
		if (FGameClock::NowMs() - UntouchableStartMs > MARIO_UNTOUCHABLE_TIME)
		{
			UntouchableStartMs = 0;
			Untouchable = 0;
		}
		if (bAttack)
		{
			if (FGameClock::NowMs() - AttackStartMs > MARIO_ATTACK_TIME)
			{
				SetAttack(false);
				if (AHitBox* Tail = GetHitBox()) Tail->SetEnabled(false);
				AttackStartMs = (ULONGLONG)-1;
				if (bKeyRunDown == false) bAttackDone = false;
				else bAttackDone = true;	// no swinging by holding the button
			}
		}
		if (bKick)
		{
			if (FGameClock::NowMs() - KickStartMs > MARIO_KICK_ANIMATION_TIME) StopKick();
		}
		if (!bAllowFly) AllowToFly();
		Fly();
		if (!bFly) bOnPlatform = false;
		else bOnPlatform = true;
		if (Y() > 624) SetState(MARIO_STATE_DIE);
	}
	MoveAndCollide(DeltaMs);
	CancelKickWhenBraking();
}

// Braking (accelerating against the direction of motion) on the ground ends a kick.
void AMario::CancelKickWhenBraking()
{
	if (!bKick || State == MARIO_STATE_DIE || bInTransform || bInIntroScene) return;
	if (Level == MARIO_LEVEL_RACCOON && bAniFly) return;	// flying animation, no brace
	if (!bOnPlatform || bSitting) return;
	float Vx = Velocity().X;
	if (Vx == 0 || bNextToWall) return;
	bool bBraking = (Vx > 0 && Accel.X < 0) || (Vx < 0 && Accel.X > 0);
	if (bBraking) StopKick();
}

#ifdef _DEBUG
static int TargetDebugId(const ICollider* Target)
{
	if (const FLegacyCollider* Legacy = dynamic_cast<const FLegacyCollider*>(Target)) return Legacy->GetLegacyObject()->GetDebugId();
	if (const UBoxComponent* TargetBox = dynamic_cast<const UBoxComponent*>(Target)) return TargetBox->GetOwner()->GetDebugId();
	return 0;
}
#endif

void AMario::OnCollisionHit(const FHitResult& Hit)
{
	FHitInfo Info;
	Info.NormalX = Hit.NormalX;
	Info.NormalY = Hit.NormalY;
	Info.Time = Hit.Time;
	if (ITrigger* Trigger = FindRole<ITrigger>(Hit.Other))
		Trigger->OnPlayerTouch(this, Info);

	// Blocking is read live, as the legacy code did (a trigger may have changed it).
	if (Hit.NormalY != 0 && Hit.Other->IsBlockingCollider())
	{
		Velocity().Y = 0;
		if (Hit.NormalY < 0)
		{
			bAniFly = false;
			bOnPlatform = true;
			bFly = false;
			bAllowFly = false;
			FlyCooldownStartMs = (ULONGLONG)-1;
			AllowFlyStartMs = (ULONGLONG)-1;
		}
	}
	if (Hit.NormalX != 0 && Hit.Other->IsBlockingCollider())
	{
		PreX = X();
		bNextToWall = true;
		Velocity().X = 0;
	}

#ifdef _DEBUG
	// GameplayInterfaces.h rule: one player-facing role per object.
	{
		int Roles = (FindRole<IStompable>(Hit.Other) != nullptr) + (FindRole<IPressable>(Hit.Other) != nullptr)
			+ (FindRole<IPickup>(Hit.Other) != nullptr) + (FindRole<IBumpable>(Hit.Other) != nullptr)
			+ (FindRole<IHarmful>(Hit.Other) != nullptr);
		if (Roles > 1) LOG(LogMario, Error, "object %d has %d player-facing roles; only the first one is used", TargetDebugId(Hit.Other), Roles);
	}
#endif
	if (IStompable* Stompable = FindRole<IStompable>(Hit.Other))
	{
		if (Hit.NormalY < 0) Stompable->OnStomped(this, Info);
		else Stompable->OnTouchedFromSide(this, Info);
	}
	else if (IPressable* Pressable = FindRole<IPressable>(Hit.Other))
	{
		if (Hit.NormalY < 0) Pressable->OnPressed(this, Info);
		else Pressable->OnTouched(this, Info);
	}
	else if (IPickup* Pickup = FindRole<IPickup>(Hit.Other))
		Pickup->OnPickedUp(this, Info);
	else if (IBumpable* Bumpable = FindRole<IBumpable>(Hit.Other))
		Bumpable->OnBumpedByPlayer(this, Info);
	else if (IHarmful* Harmful = FindRole<IHarmful>(Hit.Other))
		Harmful->OnTouchedPlayer(this, Info);
}

void AMario::CollectCoin()
{
	Coin++;
	CDataManager::getInstance()->AddCoin(1);
}

int AMario::GetAniIdSmall() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	int AniId = -1;
	if (!bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? ID_ANI_MARIO_SMALL_JUMP_RUN_RIGHT : ID_ANI_MARIO_SMALL_JUMP_RUN_LEFT;
		else
			AniId = Nx >= 0 ? ID_ANI_MARIO_SMALL_JUMP_WALK_RIGHT : ID_ANI_MARIO_SMALL_JUMP_WALK_LEFT;
	}
	else if (bSitting)
		AniId = Nx > 0 ? ID_ANI_MARIO_SIT_RIGHT : ID_ANI_MARIO_SIT_LEFT;
	else if (Vx == 0 || bNextToWall)
		AniId = Nx > 0 ? ID_ANI_MARIO_SMALL_IDLE_RIGHT : ID_ANI_MARIO_SMALL_IDLE_LEFT;
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = ID_ANI_MARIO_SMALL_BRACE_RIGHT;
		else if (bKick) AniId = ID_ANI_MARIO_SMALL_KICK_RIGHT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_SMALL_RUNNING_RIGHT;
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = ID_ANI_MARIO_SMALL_WALKING_RIGHT;
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = ID_ANI_MARIO_SMALL_BRACE_LEFT;
		else if (bKick) AniId = ID_ANI_MARIO_SMALL_KICK_LEFT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_SMALL_RUNNING_LEFT;
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = ID_ANI_MARIO_SMALL_WALKING_LEFT;
	}

	if (AniId == -1) AniId = ID_ANI_MARIO_SMALL_IDLE_RIGHT;
	return AniId;
}

int AMario::GetAniIdBig() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	int AniId = -1;
	if (!bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? ID_ANI_MARIO_JUMP_RUN_RIGHT : ID_ANI_MARIO_JUMP_RUN_LEFT;
		else
			AniId = Nx >= 0 ? ID_ANI_MARIO_JUMP_WALK_RIGHT : ID_ANI_MARIO_JUMP_WALK_LEFT;
	}
	else if (bSitting)
		AniId = Nx > 0 ? ID_ANI_MARIO_SIT_RIGHT : ID_ANI_MARIO_SIT_LEFT;
	else if (Vx == 0 || bNextToWall)
		AniId = Nx > 0 ? ID_ANI_MARIO_IDLE_RIGHT : ID_ANI_MARIO_IDLE_LEFT;
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = ID_ANI_MARIO_BRACE_RIGHT;
		else if (bKick) AniId = ID_ANI_MARIO_KICK_RIGHT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_RUNNING_RIGHT;
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = ID_ANI_MARIO_WALKING_RIGHT;
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = ID_ANI_MARIO_BRACE_LEFT;
		else if (bKick) AniId = ID_ANI_MARIO_KICK_LEFT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_RUNNING_LEFT;
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = ID_ANI_MARIO_WALKING_LEFT;
	}

	if (AniId == -1) AniId = ID_ANI_MARIO_IDLE_RIGHT;
	return AniId;
}

int AMario::GetAniIdRaccoon() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	int AniId = -1;
	if (bAniFly)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? ID_ANI_MARIO_RACCOON_FLY_FAST_RIGHT : ID_ANI_MARIO_RACCOON_FLY_FAST_LEFT;
		else
			AniId = Nx >= 0 ? ID_ANI_MARIO_RACCOON_FLY_RIGHT : ID_ANI_MARIO_RACCOON_FLY_LEFT;
	}
	else if (!bOnPlatform)
	{
		if (fabsf(Ax) == MARIO_ACCEL_RUN_X)
			AniId = Nx >= 0 ? ID_ANI_MARIO_RACCOON_JUMP_RUN_RIGHT : ID_ANI_MARIO_RACCOON_JUMP_RUN_LEFT;
		else
			AniId = Nx >= 0 ? ID_ANI_MARIO_RACCOON_JUMP_WALK_RIGHT : ID_ANI_MARIO_RACCOON_JUMP_WALK_LEFT;
	}
	else if (bSitting)
		AniId = Nx > 0 ? ID_ANI_MARIO_RACCOON_SIT_RIGHT : ID_ANI_MARIO_RACCOON_SIT_LEFT;
	else if (Vx == 0 || bNextToWall)
	{
		if (bAttack) AniId = Nx > 0 ? ID_ANI_MARIO_RACCOON_ATTACK_RIGHT : ID_ANI_MARIO_RACCOON_ATTACK_LEFT;
		else AniId = Nx > 0 ? ID_ANI_MARIO_RACCOON_IDLE_RIGHT : ID_ANI_MARIO_RACCOON_IDLE_LEFT;
	}
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = ID_ANI_MARIO_RACCOON_BRACE_RIGHT;
		else if (bKick) AniId = ID_ANI_MARIO_RACCOON_KICK_RIGHT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_RACCOON_RUNNING_RIGHT;
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = ID_ANI_MARIO_RACCOON_WALKING_RIGHT;
		if (bAttack && AniId == ID_ANI_MARIO_RACCOON_WALKING_RIGHT) AniId = ID_ANI_MARIO_RACCOON_ATTACK_RIGHT;
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = ID_ANI_MARIO_RACCOON_BRACE_LEFT;
		else if (bKick) AniId = ID_ANI_MARIO_RACCOON_KICK_LEFT;
		else if (IsRunningSpeed(Vx)) AniId = ID_ANI_MARIO_RACCOON_RUNNING_LEFT;
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = ID_ANI_MARIO_RACCOON_WALKING_LEFT;
		if (bAttack && AniId == ID_ANI_MARIO_RACCOON_WALKING_LEFT) AniId = ID_ANI_MARIO_RACCOON_ATTACK_LEFT;
	}

	if (AniId == -1) AniId = ID_ANI_MARIO_RACCOON_IDLE_RIGHT;
	return AniId;
}

void AMario::Render() const
{
	CAnimations* Animations = CAnimations::GetInstance();
	float Px = X(), Py = Y();
	if (bInTransform)
	{
		if (TransformSmallToBig == 0) return;
		if (TransformSmallToBig == -1)
			Animations->Get(Nx > 0 ? ID_ANI_MARIO_TRANSFORM_BIG_SMALL_RIGHT : ID_ANI_MARIO_TRANSFORM_BIG_SMALL_LEFT)->Render(Px, Py);
		else
			Animations->Get(Nx > 0 ? ID_ANI_MARIO_TRANSFORM_SMALL_BIG_RIGHT : ID_ANI_MARIO_TRANSFORM_SMALL_BIG_LEFT)->Render(Px, Py);
		return;
	}

	DebugOutTitle(L"Coins: %d", Coin);
	if (bInIntroScene)
	{
		Animations->Get(ID_ANI_MARIO_INTRO_SCENE_SMALL)->Render(Px, Py);
		return;
	}

	int AniId = -1;
	if (State == MARIO_STATE_DIE) AniId = ID_ANI_MARIO_DIE;
	else if (Level == MARIO_LEVEL_BIG) AniId = GetAniIdBig();
	else if (Level == MARIO_LEVEL_SMALL) AniId = GetAniIdSmall();
	else if (Level == MARIO_LEVEL_RACCOON) AniId = GetAniIdRaccoon();

	Animations->Get(AniId)->Render(Px, Py);
	DrawLegacyBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

void AMario::SetState(int InState)
{
	// DIE is the end state, cannot be changed! (The return to the world map is driven by Tick.)
	if (State == MARIO_STATE_DIE) return;
	if (AutoMoving == 1) InState = MARIO_STATE_WALKING_RIGHT;
	FVector2D& V = Velocity();
	switch (InState)
	{
	case MARIO_STATE_RUNNING_RIGHT:
		if (bSitting) break;
		MaxVx = MARIO_RUNNING_SPEED;
		Accel.X = MARIO_ACCEL_RUN_X;
		Nx = 1;
		break;
	case MARIO_STATE_RUNNING_LEFT:
		if (bSitting) break;
		MaxVx = -MARIO_RUNNING_SPEED;
		Accel.X = -MARIO_ACCEL_RUN_X;
		Nx = -1;
		break;
	case MARIO_STATE_WALKING_RIGHT:
		if (bSitting) break;
		MaxVx = MARIO_WALKING_SPEED;
		Accel.X = MARIO_ACCEL_WALK_X;
		Nx = 1;
		break;
	case MARIO_STATE_WALKING_LEFT:
		if (bSitting) break;
		MaxVx = -MARIO_WALKING_SPEED;
		Accel.X = -MARIO_ACCEL_WALK_X;
		Nx = -1;
		break;
	case MARIO_STATE_JUMP:
		if (bSitting) break;
		if (bOnPlatform)
		{
			if (!bFly)
			{
				if (IsRunningSpeed(V.X)) V.Y = -MARIO_JUMP_RUN_SPEED_Y;
				else V.Y = -MARIO_JUMP_SPEED_Y;
				if (GetLevel() == MARIO_LEVEL_RACCOON) AllowToFly();
			}
			else
			{
				if (IsRunningSpeed(V.X)) V.Y = -MARIO_FLY_SPEED_Y;
				else V.Y = -MARIO_FLY_SPEED_Y / 2;
				Accel.Y = MARIO_FLY_GRAVITY;
			}
		}
		break;
	case MARIO_STATE_FLY:
		Accel.Y = -MARIO_GRAVITY;
		break;
	case MARIO_STATE_RELEASE_JUMP:
		if (V.Y < 0) V.Y += MARIO_JUMP_SPEED_Y / 2;
		break;
	case MARIO_STATE_SIT:
		if (bOnPlatform && Level != MARIO_LEVEL_SMALL)
		{
			InState = MARIO_STATE_IDLE;
			bSitting = true;
			V.X = 0; V.Y = 0.0f;
			MoveBy(0, MARIO_SIT_HEIGHT_ADJUST);
		}
		break;
	case MARIO_STATE_SIT_RELEASE:
		if (bSitting)
		{
			bSitting = false;
			InState = MARIO_STATE_IDLE;
			MoveBy(0, -MARIO_SIT_HEIGHT_ADJUST);
		}
		break;
	case MARIO_STATE_IDLE:
		break;
	case MARIO_STATE_DIE:
		V.Y = -MARIO_JUMP_DEFLECT_SPEED;
		V.X = 0;
		Accel.X = 0;
		CDataManager::getInstance()->AddLife(-1);
		SwitchSceneStartMs = FGameClock::NowMs();
		break;
	case MARIO_STATE_KICK:
		bKick = true;
		KickStartMs = FGameClock::NowMs();
		break;
	}
	State = InState;
	UpdateBoxSize();
}

void AMario::SetLevel(int InLevel)
{
	// Adjust position to avoid falling off platform
	if (Level == MARIO_LEVEL_SMALL) MoveBy(0, -(MARIO_BIG_BBOX_HEIGHT - MARIO_SMALL_BBOX_HEIGHT) / 2);
	if (Level == MARIO_LEVEL_SMALL && InLevel == MARIO_LEVEL_BIG)
	{
		StartTransform();
		TransformSmallToBig = 1;
	}
	else if (Level == MARIO_LEVEL_BIG && InLevel == MARIO_LEVEL_SMALL)
	{
		StartTransform();
		TransformSmallToBig = -1;
	}
	if (Level == MARIO_LEVEL_RACCOON && InLevel == MARIO_LEVEL_BIG)
	{
		StartTransform();
		CObjectPool::getInstance()->getEffect()->SetValue(X(), Y(), EFFECT_TYPE_TRANSFORM, 0, 0, 0);
	}
	Level = InLevel;
	if (Level == MARIO_LEVEL_RACCOON)
	{
		StartTransform();
		CObjectPool::getInstance()->getEffect()->SetValue(X(), Y(), EFFECT_TYPE_TRANSFORM, 0, 0, 0);
		AddHitBox();
	}
	UpdateBoxSize();
}

void AMario::DamagedMario()
{
	if (Untouchable != 0) { COVERAGE("Mario.Damage.Untouchable"); return; }
	COVERAGE("Mario.Damage");
	if (Level == MARIO_LEVEL_RACCOON)
	{
		COVERAGE("Mario.Damage.TailToBig");
		SetLevel(MARIO_LEVEL_BIG);
		StartUntouchable();
	}
	else if (Level == MARIO_LEVEL_BIG)
	{
		COVERAGE("Mario.Damage.BigToSmall");
		SetLevel(MARIO_LEVEL_SMALL);
		StartUntouchable();
	}
	else if (Level == MARIO_LEVEL_SMALL)
	{
		COVERAGE("Mario.Damage.SmallDies");
		DebugOut(L">>> Mario DIE >>> \n");
		SetState(MARIO_STATE_DIE);
	}
}

void AMario::StartAttack()
{
	if (bSitting) return;
	if (AutoMoving != 0) return;
	// One swing at a time (no spamming).
	if (bAttack) return;
	AttackStartMs = FGameClock::NowMs();
	SetAttack(true);
	if (AHitBox* Tail = GetHitBox())
		Tail->Launch(FVector2D(X(), Y() + 5.0f), Nx, FVector2D((MARIO_WALKING_SPEED + 0.01f) * Nx, 0));
}

AHitBox* AMario::GetHitBox() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<AHitBox>(HitBox) : nullptr;
}

void AMario::AddHitBox()
{
	HitBox = SpawnHitBox(X(), Y());
	if (GetHitBox() == nullptr) DebugOut(L"[ERROR] Can't spawn Mario's hitbox");
}

void AMario::StopKick()
{
	bKick = false;
	KickStartMs = (ULONGLONG)-1;
}

IHoldable* AMario::GetHeldKoopas() const
{
	return GetWorld() != nullptr ? dynamic_cast<IHoldable*>(GetWorld()->Resolve(HeldKoopas)) : nullptr;
}

void AMario::HoldKoopas()
{
	if (Level == MARIO_LEVEL_RACCOON) return;
	if (bKeyRunDown == false) return;
	IHoldable* Shell = GetHeldKoopas();
	if (Shell->IsHeld())
	{
		if (Nx > 0) Shell->SetHeldPosition(X() + 13, Y() - 2);
		else Shell->SetHeldPosition(X() - 13, Y() - 2);
	}
}

void AMario::ReleaseKoopas()
{
	if (Level == MARIO_LEVEL_RACCOON) return;
	if (bKeyRunDown == true) return;
	IHoldable* Shell = GetHeldKoopas();
	if (Shell != nullptr && Shell->IsHeld())
	{
		SetState(MARIO_STATE_KICK);
		Shell->Kick(Nx > 0 ? 1 : -1);
	}
	HeldKoopas = FActorHandle();
}

void AMario::StartFly()
{
	if (State != MARIO_STATE_RUNNING_LEFT && State != MARIO_STATE_RUNNING_RIGHT
		&& State != MARIO_STATE_JUMP && State != MARIO_STATE_RELEASE_JUMP) return;
	bFly = true;
	bAniFly = true;
	FlyCooldownStartMs = FGameClock::NowMs();
}

void AMario::Fly()
{
	if (Level != MARIO_LEVEL_RACCOON || bFly == false) return;
	if (FGameClock::NowMs() - AllowFlyStartMs > MARIO_ALLOW_FLY_TIME)
	{
		bAllowFly = true;
		AllowFlyStartMs = (ULONGLONG)-1;
	}
	if (bAllowFly == false) return;
	if (FGameClock::NowMs() - FlyCooldownStartMs > MARIO_FLY_COOLDOWN_TIME)
	{
		bFly = false;
		FlyCooldownStartMs = (ULONGLONG)-1;
		Accel.Y = MARIO_GRAVITY;
	}
}

void AMario::AllowToFly()
{
	if (GetLevel() != MARIO_LEVEL_RACCOON) return;
	if (FGameClock::NowMs() - AllowFlyStartMs > MARIO_ALLOW_FLY_TIME)
	{
		AllowFlyStartMs = (ULONGLONG)-1;
		bAllowFly = true;
	}
}

void AMario::MarioDecelerate()
{
	FVector2D& V = Velocity();
	if (V.X == 0 || State != MARIO_STATE_IDLE) return;
	if (V.X > 0)
	{
		V.X -= fabsf(Accel.X) * MARIO_DECEL_RUN_X;
		if (V.X < 0)
		{
			V.X = 0;
			Accel.X = 0;
		}
	}
	else if (V.X < 0)
	{
		V.X += fabsf(Accel.X) * MARIO_DECEL_RUN_X;
		if (V.X > 0)
		{
			V.X = 0;
			Accel.X = 0;
		}
	}
}

void AMario::StartTransform()
{
	bInTransform = true;
	TransformStartMs = FGameClock::NowMs();
	// The box is updated by the callers (SetLevel ends with UpdateBoxSize).
}

void AMario::CheckingNextToWall()
{
	if (!bNextToWall) return;
	if (fabsf(PreX - X()) > 1.0f) bNextToWall = false;
}
