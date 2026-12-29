#include "PlayerCharacter.h"
#include "AudioSystem.h"
#include "FlipbookComponent.h"

#include <cmath>
#include <cstring>

#include "PlatformerGameMode.h"
#include "PlayerFlightComponent.h"
#include "PowerForms.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "PlatformerGameInstance.h"
#include "Define.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "HitBox.h"
#include "BoundingBoxDraw.h"
#include "Log.h"
#include "Effects.h"
#include "RoleLookup.h"
#include "World.h"
#include "debug.h"

APlayerCharacter::APlayerCharacter()
{
	Flight = CreateComponent<UPlayerFlightComponent>("Flight");
	Form = UPowerForm::ForLevel(Level);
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
	Box->BoxSize = Form->GetBoxSize(bSitting);
	// No collision while the power-up transform animation plays (legacy IsCollisionEnabled).
	Box->bCollisionEnabled = !bInTransform;
}

void APlayerCharacter::Tick(float DeltaMs)
{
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
		if (!Flight->IsAllowed()) AllowToFly();
		Fly();
		if (!Flight->IsFlying()) bOnPlatform = false;
		else bOnPlatform = true;
		if (bHasKillY && Y() > KillY) SetState(MARIO_STATE_DIE);	// fell out of the level
	}
	MoveAndCollide(DeltaMs);
	CancelKickWhenBraking();
}

// Braking (accelerating against the direction of motion) on the ground ends a kick.
void APlayerCharacter::CancelKickWhenBraking()
{
	if (!bKick || State == MARIO_STATE_DIE || bInTransform || bInIntroScene) return;
	if (Form->HasTail() && Flight->IsFlyAnimation()) return;	// flying animation, no brace
	if (!bOnPlatform || bSitting) return;
	float Vx = Velocity().X;
	if (Vx == 0 || bNextToWall) return;
	bool bBraking = (Vx > 0 && Accel.X < 0) || (Vx < 0 && Accel.X > 0);
	if (bBraking) StopKick();
}

#ifdef _DEBUG
static int TargetDebugId(const ICollider* Target)
{
	if (const AActor* Owner = GetTargetOwner(Target)) return Owner->GetDebugId();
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
			bOnPlatform = true;
			Flight->Land();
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
	UPlatformerGameInstance::Get().AddCoins(1);
	FAudioSystem::Get().Play("Coin");
}

void APlayerCharacter::Render() const
{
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
	else
	{
		FPlayerAnimationInput In;
		In.bOnPlatform = bOnPlatform;
		In.bSitting = bSitting;
		In.bKick = bKick;
		In.bAttack = bAttack;
		In.bAniFly = Flight->IsFlyAnimation();
		In.bNextToWall = bNextToWall;
		In.Vx = Velocity().X;
		In.Ax = Accel.X;
		In.Nx = Nx;
		AniId = Form->SelectAnimation(In);
	}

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
			if (!Flight->IsFlying())
			{
				if (IsRunningSpeed(V.X)) V.Y = -MARIO_JUMP_RUN_SPEED_Y;
				else V.Y = -MARIO_JUMP_SPEED_Y;
				if (Form->HasTail()) AllowToFly();
				FAudioSystem::Get().Play("Jump");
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
		if (bOnPlatform && Form->CanSit())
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
		FAudioSystem::Get().Play("Die");
		V.Y = -MARIO_JUMP_DEFLECT_SPEED;
		V.X = 0;
		Accel.X = 0;
		if (APlatformerGameMode* GameMode = GetWorld() != nullptr ? GetWorld()->GetAuthGameModeAs<APlatformerGameMode>() : nullptr)
			GameMode->HandlePlayerDeath(this);
		else LOG(LogMario, Error, "died without an APlatformerGameMode: no life lost, no return to the map");
		break;
	case MARIO_STATE_KICK:
		FAudioSystem::Get().Play("Kick");
		bKick = true;
		KickStartMs = FGameClock::NowMs();
		break;
	}
	State = InState;
	UpdateBoxSize();
}

bool APlayerCharacter::HasTail() const { return Form->HasTail(); }
bool APlayerCharacter::IsFlying() const { return Flight->IsFlying(); }
bool APlayerCharacter::IsFlyAllowed() const { return Flight->IsAllowed(); }
void APlayerCharacter::StartAllowFly() { Flight->StartAllowWindow(); }

void APlayerCharacter::SetLevel(int InLevel)
{
	if (UPowerForm::ForLevel(InLevel) == nullptr)
	{
		LOG(LogMario, Error, "SetLevel: unknown level %d", InLevel);
		return;
	}
	if (InLevel != Level) FAudioSystem::Get().Play(InLevel > Level ? "PowerUp" : "PowerDown");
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
	Form = UPowerForm::ForLevel(Level);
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
	FCoverage::Hit(Form->GetDamageCoverageName());
	int NextLevel = Form->GetLevelOnDamaged();
	if (NextLevel != 0)
	{
		SetLevel(NextLevel);
		StartUntouchable();
	}
	else
	{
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
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<IHoldable>(HeldKoopas) : nullptr;
}

void APlayerCharacter::HoldKoopas()
{
	if (!Form->CanHoldShell()) return;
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
	if (!Form->CanHoldShell()) return;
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
	Flight->Start();
}

void APlayerCharacter::Fly()
{
	if (!Form->HasTail()) return;
	if (Flight->Update()) Accel.Y = MARIO_GRAVITY;	// the flight is over: normal gravity again
}

void APlayerCharacter::AllowToFly()
{
	if (!Form->HasTail()) return;
	Flight->AllowIfReady();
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
