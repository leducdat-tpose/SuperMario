#include "Mushroom.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "RoleLookup.h"
#include "BoundingBoxDraw.h"
#include "PlayerCharacter.h"
#include "Effects.h"

AMushroom::AMushroom()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("Mushroom");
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

void AMushroom::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("Mushroom.Hit");
	if (!Hit.Other->IsBlockingCollider()) return;
	if (IsBoxOf<AMushroom>(Hit.Other)) return;
	if (Hit.NormalY != 0) Velocity().Y = 0;
	else if (Hit.NormalX != 0) Velocity().X = -Velocity().X;
}

void AMushroom::Render() const
{
	FVector2D Location = GetActorLocation();
	{ Sprite->Play(bGreen ? "Green" : "Idle"); Sprite->RenderAt(Location.X, Location.Y); }
	DrawBoundingBox(Location, Box->GetCollisionBox());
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
void AMushroom::OnPickedUp(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Mushroom");
	Destroy();

	if (Player->GetLevel() == MARIO_LEVEL_SMALL)
	{
		Player->SetLevel(MARIO_LEVEL_BIG);
		FEffectPool::Get().Play(Player->GetPlayerX(), Player->GetPlayerY(), EFFECT_TYPE_POINT, 1000);
	}
	else if (Player->GetLevel() == MARIO_LEVEL_RACCOON)
	{
		FEffectPool::Get().Play(Player->GetPlayerX(), Player->GetPlayerY(), EFFECT_TYPE_1UP, 0);
	}
	Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
}
