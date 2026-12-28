#include "PlayerCharacter.h"
#include "FlipbookComponent.h"

#include <cmath>
#include <cstring>

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "DataManager.h"
#include "Define.h"
#include "Game.h"
#include "HitBox.h"
#include "BoundingBoxDraw.h"
#include "Log.h"
#include "Effects.h"
#include "RoleLookup.h"
#include "World.h"
#include "debug.h"

APlayerCharacter::APlayerCharacter()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("Mario");
	RenderLayer = ERenderLayer::Player;
	// The legacy player was updated every step (the 300 px range is measured from it anyway).
	bAlwaysTick = true;
	Accel.Y = MARIO_GRAVITY;
	Box->BlockingQuery = [this]() { return State != MARIO_STATE_DIE && Untouchable == 0; };
	UpdateBoxSize();
}

void APlayerCharacter::Init(bool bInIntro) { SetInIntroScene(bInIntro); }

// The legacy GetBoundingBox (integer half sizes; UBoxComponent rounds the same way).
void APlayerCharacter::UpdateBoxSize()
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

void APlayerCharacter::Tick(float DeltaMs)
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
void APlayerCharacter::CancelKickWhenBraking()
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
	if (const UBoxComponent* TargetBox = dynamic_cast<const UBoxComponent*>(Target)) return TargetBox->GetOwner()->GetDebugId();
	return 0;
}
#endif

void APlayerCharacter::OnCollisionHit(const FHitResult& Hit)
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

void APlayerCharacter::CollectCoin()
{
	Coin++;
	CDataManager::getInstance()->AddCoin(1);
}

const char* APlayerCharacter::GetAnimationSmall() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	const char* AniId = nullptr;
	if (!bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? "SmallJumpRunRight" : "SmallJumpRunLeft";
		else
			AniId = Nx >= 0 ? "SmallJumpWalkRight" : "SmallJumpWalkLeft";
	}
	else if (bSitting)
		AniId = Nx > 0 ? "SitRight" : "SitLeft";
	else if (Vx == 0 || bNextToWall)
		AniId = Nx > 0 ? "SmallIdleRight" : "SmallIdleLeft";
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "SmallBraceRight";
		else if (bKick) AniId = "SmallKickRight";
		else if (IsRunningSpeed(Vx)) AniId = "SmallRunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "SmallWalkingRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "SmallBraceLeft";
		else if (bKick) AniId = "SmallKickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "SmallRunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "SmallWalkingLeft";
	}

	if (AniId == nullptr) AniId = "SmallIdleRight";
	return AniId;
}

const char* APlayerCharacter::GetAnimationBig() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	const char* AniId = nullptr;
	if (!bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? "JumpRunRight" : "JumpRunLeft";
		else
			AniId = Nx >= 0 ? "JumpWalkRight" : "JumpWalkLeft";
	}
	else if (bSitting)
		AniId = Nx > 0 ? "SitRight" : "SitLeft";
	else if (Vx == 0 || bNextToWall)
		AniId = Nx > 0 ? "IdleRight" : "IdleLeft";
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "BraceRight";
		else if (bKick) AniId = "KickRight";
		else if (IsRunningSpeed(Vx)) AniId = "RunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "WalkingRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "BraceLeft";
		else if (bKick) AniId = "KickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "RunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "WalkingLeft";
	}

	if (AniId == nullptr) AniId = "IdleRight";
	return AniId;
}

const char* APlayerCharacter::GetAnimationRaccoon() const
{
	float Vx = Velocity().X;
	float Ax = Accel.X;
	const char* AniId = nullptr;
	if (bAniFly)
	{
		if (IsRunningSpeed(Vx))
			AniId = Nx >= 0 ? "RaccoonFlyFastRight" : "RaccoonFlyFastLeft";
		else
			AniId = Nx >= 0 ? "RaccoonFlyRight" : "RaccoonFlyLeft";
	}
	else if (!bOnPlatform)
	{
		if (fabsf(Ax) == MARIO_ACCEL_RUN_X)
			AniId = Nx >= 0 ? "RaccoonJumpRunRight" : "RaccoonJumpRunLeft";
		else
			AniId = Nx >= 0 ? "RaccoonJumpWalkRight" : "RaccoonJumpWalkLeft";
	}
	else if (bSitting)
		AniId = Nx > 0 ? "RaccoonSitRight" : "RaccoonSitLeft";
	else if (Vx == 0 || bNextToWall)
	{
		if (bAttack) AniId = Nx > 0 ? "RaccoonAttackRight" : "RaccoonAttackLeft";
		else AniId = Nx > 0 ? "RaccoonIdleRight" : "RaccoonIdleLeft";
	}
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "RaccoonBraceRight";
		else if (bKick) AniId = "RaccoonKickRight";
		else if (IsRunningSpeed(Vx)) AniId = "RaccoonRunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "RaccoonWalkingRight";
		if (bAttack && AniId != nullptr && strcmp(AniId, "RaccoonWalkingRight") == 0) AniId = "RaccoonAttackRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "RaccoonBraceLeft";
		else if (bKick) AniId = "RaccoonKickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "RaccoonRunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "RaccoonWalkingLeft";
		if (bAttack && AniId != nullptr && strcmp(AniId, "RaccoonWalkingLeft") == 0) AniId = "RaccoonAttackLeft";
	}

	if (AniId == nullptr) AniId = "RaccoonIdleRight";
	return AniId;
}

void APlayerCharacter::Render() const
{
	CAnimations* Animations = CAnimations::GetInstance();
	float Px = X(), Py = Y();
	if (bInTransform)
	{
		if (TransformSmallToBig == 0) return;
		if (TransformSmallToBig == -1)
			{ Sprite->Play(Nx > 0 ? "TransformBigSmallRight" : "TransformBigSmallLeft"); Sprite->RenderAt(Px, Py); }
		else
			{ Sprite->Play(Nx > 0 ? "TransformSmallBigRight" : "TransformSmallBigLeft"); Sprite->RenderAt(Px, Py); }
		return;
	}

	DebugOutTitle(L"Coins: %d", Coin);
	if (bInIntroScene)
	{
		{ Sprite->Play("IntroSceneSmall"); Sprite->RenderAt(Px, Py); }
		return;
	}

	const char* AniId = nullptr;
	if (State == MARIO_STATE_DIE) AniId = "Die";
	else if (Level == MARIO_LEVEL_BIG) AniId = GetAnimationBig();
	else if (Level == MARIO_LEVEL_SMALL) AniId = GetAnimationSmall();
	else if (Level == MARIO_LEVEL_RACCOON) AniId = GetAnimationRaccoon();

	if (AniId != nullptr) { Sprite->Play(AniId); Sprite->RenderAt(Px, Py); }
	DrawBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

void APlayerCharacter::SetState(int InState)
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

void APlayerCharacter::SetLevel(int InLevel)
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
		FEffectPool::Get().Play(X(), Y(), EFFECT_TYPE_TRANSFORM, 0, 0, 0);
	}
	Level = InLevel;
	if (Level == MARIO_LEVEL_RACCOON)
	{
		StartTransform();
		FEffectPool::Get().Play(X(), Y(), EFFECT_TYPE_TRANSFORM, 0, 0, 0);
		AddHitBox();
	}
	UpdateBoxSize();
}

void APlayerCharacter::DamagedMario()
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

void APlayerCharacter::StartAttack()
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

AHitBox* APlayerCharacter::GetHitBox() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<AHitBox>(HitBox) : nullptr;
}

void APlayerCharacter::AddHitBox()
{
	HitBox = SpawnHitBox(X(), Y());
	if (GetHitBox() == nullptr) DebugOut(L"[ERROR] Can't spawn Mario's hitbox");
}

void APlayerCharacter::StopKick()
{
	bKick = false;
	KickStartMs = (ULONGLONG)-1;
}

IHoldable* APlayerCharacter::GetHeldKoopas() const
{
	return GetWorld() != nullptr ? dynamic_cast<IHoldable*>(GetWorld()->Resolve(HeldKoopas)) : nullptr;
}

void APlayerCharacter::HoldKoopas()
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

void APlayerCharacter::ReleaseKoopas()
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

void APlayerCharacter::StartFly()
{
	if (State != MARIO_STATE_RUNNING_LEFT && State != MARIO_STATE_RUNNING_RIGHT
		&& State != MARIO_STATE_JUMP && State != MARIO_STATE_RELEASE_JUMP) return;
	bFly = true;
	bAniFly = true;
	FlyCooldownStartMs = FGameClock::NowMs();
}

void APlayerCharacter::Fly()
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

void APlayerCharacter::AllowToFly()
{
	if (GetLevel() != MARIO_LEVEL_RACCOON) return;
	if (FGameClock::NowMs() - AllowFlyStartMs > MARIO_ALLOW_FLY_TIME)
	{
		AllowFlyStartMs = (ULONGLONG)-1;
		bAllowFly = true;
	}
}

void APlayerCharacter::MarioDecelerate()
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

void APlayerCharacter::StartTransform()
{
	bInTransform = true;
	TransformStartMs = FGameClock::NowMs();
	// The box is updated by the callers (SetLevel ends with UpdateBoxSize).
}

void APlayerCharacter::CheckingNextToWall()
{
	if (!bNextToWall) return;
	if (fabsf(PreX - X()) > 1.0f) bNextToWall = false;
}
