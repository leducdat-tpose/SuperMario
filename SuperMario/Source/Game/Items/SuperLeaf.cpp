#include "SuperLeaf.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "LegacyDraw.h"
#include "Mario.h"
#include "ObjectPool.h"

ASuperLeaf::ASuperLeaf()
{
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

static bool IsSuperLeaf(const ICollider* Other)
{
	const UBoxComponent* OtherBox = dynamic_cast<const UBoxComponent*>(Other);
	return OtherBox != nullptr && dynamic_cast<ASuperLeaf*>(OtherBox->GetOwner()) != nullptr;
}

void ASuperLeaf::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("SuperLeaf.Hit");
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsSuperLeaf(Hit.Other)) return;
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
	CAnimations::GetInstance()->Get(ID_ANI_SUPERLEAF)->Render(Location.X, Location.Y);
	DrawLegacyBoundingBox(Location, Box->GetCollisionBox());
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
void ASuperLeaf::OnPickedUp(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.SuperLeaf");
	Destroy();
	if (Player->GetLevel() == MARIO_LEVEL_BIG) Player->SetLevel(MARIO_LEVEL_RACCOON);
	CObjectPool::getInstance()->getEffect()->SetValue(Player->GetPositionX(), Player->GetPositionY(), EFFECT_TYPE_POINT, 1000);
}
