#include "Coin.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "LegacyCollision.h"
#include "Mario.h"
#include "ObjectPool.h"
#include "World.h"

ACoin::ACoin()
{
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


// The lucky box is the only IBumpable (a legacy object, or a migrated actor implementing the role).
static bool IsBumpable(const ICollider* Other)
{
	if (const FLegacyCollider* Legacy = dynamic_cast<const FLegacyCollider*>(Other))
		return Legacy->GetLegacyObject()->AsBumpable() != nullptr;
	if (const UBoxComponent* OtherBox = dynamic_cast<const UBoxComponent*>(Other))
		return dynamic_cast<IBumpable*>(OtherBox->GetOwner()) != nullptr;
	return false;
}

void ACoin::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("Coin.Hit");
	if (!IsBumpable(Hit.Other)) return;
	// A coin from a box vanishes when it falls back onto one.
	COVERAGE("Coin.Luckybox");
	if (Hit.NormalY < 0)
	{
		FVector2D Location = GetActorLocation();
		CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
		Destroy();
	}
}

// Moved from CMario::OnCollisionWithCoin (by way of CCoin).
void ACoin::OnPickedUp(CMario* Player, CCollisionEvent* Event)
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
	CAnimations::GetInstance()->Get(ID_ANI_COIN)->Render(Location.X, Location.Y);
}
