#include "Spiker.h"

#include <algorithm>

#include "BoundingBoxDraw.h"
#include "BoxComponent.h"
#include "CollisionSystem.h"
#include "Coverage.h"
#include "Effects.h"
#include "FlipbookComponent.h"
#include "GameClock.h"
#include "Koopas.h"
#include "PlayerTypes.h"
#include "RoleLookup.h"
#include "World.h"

ASpiker::ASpiker() : AEnemyBase("Spiker")
{
	RenderLayer = ERenderLayer::Enemies;
	Accel = FVector2D(0.0f, SPIKER_GRAVITY);
	Box->BoxSize = FVector2D(SPIKER_BBOX_WIDTH, SPIKER_BBOX_HEIGHT);
}

void ASpiker::Init(int InDirection)
{
	Direction = InDirection < 0 ? -1 : 1;
	State = SPIKER_STATE_WALKING;
	Velocity().X = SPIKER_WALKING_SPEED * Direction;
}

void ASpiker::Turn()
{
	Direction = -Direction;
	Velocity().X = SPIKER_WALKING_SPEED * Direction;
}

bool ASpiker::HasGroundAhead() const
{
	FBox2D Body = Box->GetCollisionBox();
	float FrontX = Direction < 0 ? Body.Min.X - 1.0f : Body.Max.X + 1.0f;
	FBox2D Probe(FVector2D(FrontX - 1.0f, Body.Max.Y), FVector2D(FrontX + 1.0f, Body.Max.Y + SPIKER_PROBE_DEPTH));
	std::vector<ICollider*> Targets;
	GetWorld()->GatherColliders(Targets);
	// The player's box blocks enemies but is not ground to walk onto.
	Targets.erase(std::remove_if(Targets.begin(), Targets.end(),
		[](ICollider* T) { return FindRole<IPlayer>(T) != nullptr; }), Targets.end());
	return FCollisionSystem::AnyBlockingOverlap(Probe, Targets, Box);
}

void ASpiker::Tick(float DeltaMs)
{
	if (State == SPIKER_STATE_KNOCKED_OUT && FGameClock::NowMs() - KnockedOutMs > SPIKER_KNOCKED_OUT_TIMEOUT)
	{
		Destroy();
		return;
	}
	if (State == SPIKER_STATE_WALKING && bOnGround && !HasGroundAhead())
	{
		COVERAGE("Spiker.Edge");
		Turn();
	}
	bOnGround = false;
	IntegrateVelocity(DeltaMs);
	MoveAndCollide(DeltaMs);
}

void ASpiker::OnCollisionHit(const FHitResult& Hit)
{
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IPlayer* Player = FindRole<IPlayer>(Hit.Other))
	{
		// Walking (or falling) into the player hurts them; their box is not ground or a wall to it.
		// The player coming down on it lands on its spikes (OnStomped).
		if (Hit.NormalY > 0)
		{
			FHitInfo Info;
			Info.NormalY = -1;
			Info.Time = Hit.Time;
			OnStomped(Player, Info);
		}
		else if (State == SPIKER_STATE_WALKING)
		{
			COVERAGE("Spiker.HitPlayer");
			Player->DamagedMario();
		}
		return;
	}
	FVector2D& V = Velocity();
	if (Hit.NormalY < 0) { V.Y = 0; bOnGround = true; }
	else if (Hit.NormalY > 0) V.Y = 0;
	else if (Hit.NormalX != 0 && State == SPIKER_STATE_WALKING)
	{
		COVERAGE("Spiker.Wall");
		Turn();
	}
}

void ASpiker::Render() const
{
	const char* AniId = Direction < 0 ? "WalkingLeft" : "WalkingRight";
	if (State == SPIKER_STATE_KNOCKED_OUT) AniId = "KnockedOut";
	FVector2D Location = GetActorLocation();
	Sprite->Play(AniId);
	// The body fills rows 2..13 of its 16 px cell: draw it so its feet are on the box's bottom.
	Sprite->RenderAt(Location.X, Location.Y - 1);
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

void ASpiker::OnStomped(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Spiker");
	if (State != SPIKER_STATE_WALKING) return;
	COVERAGE("Mario.Spiker.Spikes");
	Player->DamagedMario();
}

void ASpiker::OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Spiker");
	if (State != SPIKER_STATE_WALKING) return;
	COVERAGE("Mario.Spiker.Damage");
	Player->DamagedMario();
}

void ASpiker::TakeDamage(const FDamageEvent& Damage)
{
	if (State != SPIKER_STATE_WALKING) return;
	if (Damage.Type == EDamageType::Shell && Damage.CauserState != KOOPAS_STATE_HIDE_MOVING) return;
	COVERAGE(Damage.Type == EDamageType::Tail ? "HitBox.Spiker" : "Koopas.Spiker");
	FVector2D Location = GetActorLocation();
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 200);
	State = SPIKER_STATE_KNOCKED_OUT;
	KnockedOutMs = FGameClock::NowMs();
	Velocity() = FVector2D(Damage.CauserX < Location.X ? 0.05f : -0.05f, -SPIKER_KNOCK_SPEED);
	bCanScan = false;	// falls through the level
}
