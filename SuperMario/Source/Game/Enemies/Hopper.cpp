#include "Hopper.h"

#include "AudioSystem.h"
#include "BoundingBoxDraw.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "Effects.h"
#include "FlipbookComponent.h"
#include "GameClock.h"
#include "Koopas.h"
#include "Level.h"
#include "PlayerTypes.h"
#include "RoleLookup.h"

AHopper::AHopper() : AEnemyBase("Hopper")
{
	RenderLayer = ERenderLayer::Enemies;
	Accel = FVector2D(0.0f, HOPPER_GRAVITY);
	Box->BoxSize = FVector2D(HOPPER_BBOX_WIDTH, HOPPER_BBOX_HEIGHT);
}

void AHopper::Init() { SetState(HOPPER_STATE_WAIT); }

void AHopper::Tick(float DeltaMs)
{
	unsigned long long Elapsed = FGameClock::NowMs() - StateStartMs;
	if (State == HOPPER_STATE_SQUASHED && Elapsed > HOPPER_DIE_TIMEOUT) { Destroy(); return; }
	if (State == HOPPER_STATE_KNOCKED_OUT && Elapsed > HOPPER_KNOCKED_OUT_TIMEOUT) { Destroy(); return; }
	if (State == HOPPER_STATE_WAIT && bOnGround && Elapsed > HOPPER_WAIT_MS)
	{
		IPlayer* Player = ULevel::GetCurrentPlayer();
		float PlayerX = 0, PlayerY = 0;
		if (Player != nullptr) Player->GetPlayerPosition(PlayerX, PlayerY);
		float DX = PlayerX - GetActorLocation().X;
		if (Player != nullptr && DX < HOPPER_SIGHT && DX > -HOPPER_SIGHT)
		{
			COVERAGE("Hopper.Hop");
			SetState(HOPPER_STATE_JUMP);
			Velocity() = FVector2D(DX < 0 ? -HOPPER_HOP_SPEED_X : HOPPER_HOP_SPEED_X, -HOPPER_JUMP_SPEED);
		}
		else StateStartMs = FGameClock::NowMs();	// look again after another wait
	}
	bOnGround = false;
	IntegrateVelocity(DeltaMs);
	MoveAndCollide(DeltaMs);
}

void AHopper::OnCollisionHit(const FHitResult& Hit)
{
	if (!Hit.Other->IsBlockingCollider()) return;
	// The player's box blocks enemies (while they can be hurt), but it is not ground: landing on
	// the player's head would otherwise leave the hopper riding it, as the player's own sweep can
	// miss that contact (it sees the hopper's speed of the step before).
	if (IPlayer* Player = FindRole<IPlayer>(Hit.Other))
	{
		// The player above it (coming down on it): a stomp, as if the player's sweep had seen it.
		if (Hit.NormalY > 0)
		{
			FHitInfo Info;
			Info.NormalY = -1;
			Info.Time = Hit.Time;
			OnStomped(Player, Info);
		}
		else if (State == HOPPER_STATE_JUMP || State == HOPPER_STATE_WAIT)
		{
			COVERAGE("Hopper.HitPlayer");
			Player->DamagedMario();
		}
		return;
	}
	FVector2D& V = Velocity();
	if (Hit.NormalY < 0)
	{
		bOnGround = true;
		V = FVector2D(0.0f, 0.0f);
		if (State == HOPPER_STATE_JUMP)
		{
			COVERAGE("Hopper.Land");
			SetState(HOPPER_STATE_WAIT);
		}
	}
	else if (Hit.NormalY > 0) V.Y = 0;		// head against a ceiling
	else if (Hit.NormalX != 0) V.X = -V.X;
}

void AHopper::Render() const
{
	const char* AniId = "Idle";
	if (State == HOPPER_STATE_JUMP) AniId = "Jump";
	else if (State == HOPPER_STATE_SQUASHED) AniId = "Squash";
	else if (State == HOPPER_STATE_KNOCKED_OUT) AniId = "KnockedOut";
	FVector2D Location = GetActorLocation();
	Sprite->Play(AniId);
	// The squashed frame's body sits on the bottom of its cell: draw it on the ground.
	Sprite->RenderAt(Location.X, State == HOPPER_STATE_SQUASHED ? Location.Y - (16 - HOPPER_BBOX_HEIGHT_SQUASH) / 2 + 1 : Location.Y);
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

void AHopper::SetState(int InState)
{
	State = InState;
	StateStartMs = FGameClock::NowMs();
	FVector2D Location = GetActorLocation();
	if (State == HOPPER_STATE_SQUASHED)
	{
		Location.Y += (HOPPER_BBOX_HEIGHT - HOPPER_BBOX_HEIGHT_SQUASH) / 2;
		Box->BoxSize = FVector2D(HOPPER_BBOX_WIDTH, HOPPER_BBOX_HEIGHT_SQUASH);
		Velocity() = FVector2D(0.0f, 0.0f);
		Accel.Y = 0;
		SetActorLocation(Location);
	}
}

void AHopper::KnockOut(int Direction)
{
	FVector2D Location = GetActorLocation();
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
	SetState(HOPPER_STATE_KNOCKED_OUT);
	Velocity() = FVector2D(0.05f * Direction, -HOPPER_KNOCK_SPEED);
	bCanScan = false;	// falls through the level
}

void AHopper::OnStomped(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Hopper");
	if (State == HOPPER_STATE_SQUASHED || State == HOPPER_STATE_KNOCKED_OUT) return;
	COVERAGE("Mario.Hopper.Stomp");
	FVector2D Location = GetActorLocation();
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
	SetState(HOPPER_STATE_SQUASHED);
	Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	FAudioSystem::Get().Play("Stomp");
}

void AHopper::OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Hopper");
	if (State == HOPPER_STATE_SQUASHED || State == HOPPER_STATE_KNOCKED_OUT) return;
	COVERAGE("Mario.Hopper.Damage");
	Player->DamagedMario();
}

void AHopper::TakeDamage(const FDamageEvent& Damage)
{
	if (State == HOPPER_STATE_SQUASHED || State == HOPPER_STATE_KNOCKED_OUT) return;
	if (Damage.Type == EDamageType::Shell && Damage.CauserState != KOOPAS_STATE_HIDE_MOVING) return;
	COVERAGE(Damage.Type == EDamageType::Tail ? "HitBox.Hopper" : "Koopas.Hopper");
	KnockOut(Damage.CauserX < GetActorLocation().X ? 1 : -1);
}
