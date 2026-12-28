#include "Coin.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "RoleLookup.h"
#include "PlayerCharacter.h"
#include "Effects.h"
#include "World.h"

ACoin::ACoin()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("Coin");
	RenderLayer = ERenderLayer::Items;
	Box->BoxSize = FVector2D((float)COIN_BBOX_WIDTH, (float)COIN_BBOX_HEIGHT);
}

void ACoin::InitFromLuckyBox()
{
	Accel.Y = -COIN_GRAVITY;
	FlyStartMs = FGameClock::NowMs();
	bFlyingUp = true;
}

void ACoin::Tick(float DeltaMs)
{
	if (bCollected) return;
	// TODO(movement): velocity is assigned from acceleration * dt, so it only matches the original
	// tuning because the step is always UGameEngine::FixedStepMs.
	// Assigned, not integrated (velocity = accel * dt), as the legacy coin did.
	Velocity().Y = Accel.Y * DeltaMs;
	Velocity().X = Accel.X * DeltaMs;
	if (bFlyingUp && FGameClock::NowMs() - FlyStartMs > TIME_FLY_UP)
	{
		Accel.Y = COIN_GRAVITY;
		bFlyingUp = false;
	}
	MoveAndCollide(DeltaMs);
}


void ACoin::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("Coin.Hit");
	if (FindRole<IBumpable>(Hit.Other) == nullptr) return;	// the lucky box is the only IBumpable
	// A coin from a box vanishes when it falls back onto one.
	COVERAGE("Coin.Luckybox");
	if (Hit.NormalY < 0)
	{
		FVector2D Location = GetActorLocation();
		FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
		Destroy();
	}
}

// Moved from CMario::OnCollisionWithCoin (by way of CCoin).
void ACoin::OnPickedUp(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Coin");
	if (bOwnedByBrick)
	{
		bCollected = true;
		Box->bCollisionEnabled = false;
	}
	else Destroy();
	Player->CollectCoin();
}

void ACoin::Render() const
{
	if (bCollected) return;
	FVector2D Location = GetActorLocation();
	{ Sprite->Play("Idle"); Sprite->RenderAt(Location.X, Location.Y); }
}
