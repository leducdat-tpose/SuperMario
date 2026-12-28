#include "SuperLeaf.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "RoleLookup.h"
#include "GameClock.h"
#include "BoundingBoxDraw.h"
#include "PlayerCharacter.h"
#include "Effects.h"

ASuperLeaf::ASuperLeaf()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("SuperLeaf");
	RenderLayer = ERenderLayer::Items;
	Box->BoxSize = FVector2D(SUPERLEAF_BBOX_WIDTH, SUPERLEAF_BBOX_HEIGHT);
	Accel = FVector2D(0.0f, SUPERLEAF_GRAVITY);
}

void ASuperLeaf::Init()
{
	SetState(SUPERLEAF_STATE_FALL_LEFT);
}

void ASuperLeaf::Tick(float DeltaMs)
{
	// Mixed, as the legacy leaf: vertical velocity assigned (accel * dt), horizontal integrated.
	// TODO(movement): the assignment only matches the original tuning because the step is fixed.
	Velocity().Y = Accel.Y * DeltaMs;
	Velocity().X += Accel.X * DeltaMs;
	if ((FGameClock::NowMs() - FallStartMs > SUPERLEAF_TIME_TURN_STATE) && (State == SUPERLEAF_STATE_FALL_LEFT))
	{
		SetState(SUPERLEAF_STATE_FALL_RIGHT);
	}
	else if ((FGameClock::NowMs() - FallStartMs > SUPERLEAF_TIME_TURN_STATE) && (State == SUPERLEAF_STATE_FALL_RIGHT))
	{
		SetState(SUPERLEAF_STATE_FALL_LEFT);
	}
	MoveAndCollide(DeltaMs);
}

void ASuperLeaf::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("SuperLeaf.Hit");
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsBoxOf<ASuperLeaf>(Hit.Other)) return;
	if (Hit.NormalY != 0)
	{
		COVERAGE("SuperLeaf.Landed");
		Velocity().Y = 0;
		bCanScan = false;	// the legacy inverted flag: a landed leaf stops colliding (see the class comment)
	}
}

void ASuperLeaf::Render() const
{
	FVector2D Location = GetActorLocation();
	{ Sprite->Play("Idle"); Sprite->RenderAt(Location.X, Location.Y); }
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

void ASuperLeaf::SetState(int InState)
{
	State = InState;
	switch (State)
	{
	case SUPERLEAF_STATE_FALL_LEFT:
		FallStartMs = FGameClock::NowMs();
		Velocity().X = -SUPERLEAF_SPEED;
		break;
	case SUPERLEAF_STATE_FALL_RIGHT:
		FallStartMs = FGameClock::NowMs();
		Velocity().X = SUPERLEAF_SPEED;
		break;
	}
}

// Moved from CMario::OnCollisionWithSuperLeaf, by way of CSuperLeaf.
void ASuperLeaf::OnPickedUp(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.SuperLeaf");
	Destroy();
	if (Player->GetLevel() == MARIO_LEVEL_BIG) Player->SetLevel(MARIO_LEVEL_RACCOON);
	FEffectPool::Get().Play(Player->GetPlayerX(), Player->GetPlayerY(), EFFECT_TYPE_POINT, 1000);
}
