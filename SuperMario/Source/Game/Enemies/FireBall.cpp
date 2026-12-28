#include "FireBall.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "BoundingBoxDraw.h"
#include "PlayerCharacter.h"

AFireBall::AFireBall()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("FireBall");
	RenderLayer = ERenderLayer::Enemies;
	Box->BoxSize = FVector2D(FIREBALL_BBOX_WIDTH, FIREBALL_BBOX_HEIGHT);
	bCanScan = false;
}

void AFireBall::Init(float DistanceX, float DistanceY)
{
	if (DistanceX < 0 && DistanceY > 0)
	{
		Accel = FVector2D(-FIREBALL_SPEED, FIREBALL_GRAVITY);
	}
	else if (DistanceX > 0 && DistanceY > 0)
	{
		Accel = FVector2D(FIREBALL_SPEED, FIREBALL_GRAVITY);
	}
	else if (DistanceX < 0 && DistanceY < 0)
	{
		Accel = FVector2D(-FIREBALL_SPEED, -FIREBALL_GRAVITY);
	}
	else if (DistanceX > 0 && DistanceY < 0)
	{
		Accel = FVector2D(FIREBALL_SPEED, -FIREBALL_GRAVITY);
	}
	// No match (a zero distance): Accel stays zero (FVector2D default), the ball stands still.
	DisableStartMs = FGameClock::NowMs();
}

void AFireBall::Tick(float DeltaMs)
{
	// Assigned, not integrated (velocity = accel * dt), as the legacy fireball did.
	// TODO(movement): only matches the original tuning because the step is fixed.
	Velocity().Y = Accel.Y * DeltaMs;
	Velocity().X = Accel.X * DeltaMs;
	if (FGameClock::NowMs() - DisableStartMs > FIREBALL_TIME_ENABLE)
	{
		Destroy();	// like the legacy Delete(): Process below then does nothing (inactive source)
	}
	MoveAndCollide(DeltaMs);
}

void AFireBall::Render() const
{
	FVector2D Location = GetActorLocation();
	{ Sprite->Play("Idle"); Sprite->RenderAt(Location.X, Location.Y); }
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

// Moved from CMario::OnCollisionWithFireBall, by way of CFireBall.
void AFireBall::OnTouchedPlayer(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.FireBall");
	Player->DamagedMario();
}
