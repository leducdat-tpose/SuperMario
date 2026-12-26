#include "Mushroom.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "LegacyDraw.h"
#include "Mario.h"
#include "ObjectPool.h"

AMushroom::AMushroom()
{
	RenderLayer = ERenderLayer::Items;
	Box->BoxSize = FVector2D(MUSHROOM_BBOX_WIDTH, MUSHROOM_BBOX_HEIGHT);
	Accel = FVector2D(0.0f, MUSHROOM_GRAVITY);
}

void AMushroom::Init(bool bInGreen)
{
	bGreen = bInGreen;
	SetState(MUSHROOM_STATE_WALKING);
}

void AMushroom::Tick(float DeltaMs)
{
	IntegrateVelocity(DeltaMs);
	if (State == MUSHROOM_STATE_DIE)
	{
		Destroy();
		return;
	}
	MoveAndCollide(DeltaMs);
}

static bool IsMushroom(const ICollider* Other)
{
	const UBoxComponent* OtherBox = dynamic_cast<const UBoxComponent*>(Other);
	return OtherBox != nullptr && dynamic_cast<AMushroom*>(OtherBox->GetOwner()) != nullptr;
}

void AMushroom::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("Mushroom.Hit");
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsMushroom(Hit.Other)) return;
	if (Hit.NormalY != 0) Velocity().Y = 0;
	else if (Hit.NormalX != 0) Velocity().X = -Velocity().X;
}

void AMushroom::Render() const
{
	FVector2D Location = GetActorLocation();
	CAnimations::GetInstance()->Get(bGreen ? ID_ANI_MUSHROOM_GREEN : ID_ANI_MUSHROOM)->Render(Location.X, Location.Y);
	DrawLegacyBoundingBox(Location, Box->GetCollisionBox());
}

void AMushroom::SetState(int InState)
{
	State = InState;
	switch (State)
	{
	case MUSHROOM_STATE_IDLE:
	case MUSHROOM_STATE_DIE:
		Velocity() = FVector2D();
		Accel.Y = 0;
		break;
	case MUSHROOM_STATE_WALKING:
		Velocity().X = -MUSHROOM_WALKING_SPEED;
		break;
	}
}

// Moved from CMario::OnCollisionWithMushroom, by way of CMushroom.
void AMushroom::OnPickedUp(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.Mushroom");
	Destroy();

	if (Player->GetLevel() == MARIO_LEVEL_SMALL)
	{
		Player->SetLevel(MARIO_LEVEL_BIG);
		CObjectPool::getInstance()->getEffect()->SetValue(Player->GetPositionX(), Player->GetPositionY(), EFFECT_TYPE_POINT, 1000);
	}
	else if (Player->GetLevel() == MARIO_LEVEL_RACCOON)
	{
		CObjectPool::getInstance()->getEffect()->SetValue(Player->GetPositionX(), Player->GetPositionY(), EFFECT_TYPE_1UP, 0);
	}
	Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
}
