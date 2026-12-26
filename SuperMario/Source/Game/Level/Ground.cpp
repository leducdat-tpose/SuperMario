#include "Ground.h"

#include "BoxComponent.h"
#include "Sprites.h"

AGround::AGround()
{
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Tiles;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->BoxSize = FVector2D(GROUND_BBOX_WIDTH, GROUND_BBOX_HEIGHT);
	Box->AttachTo(GetRootComponent());
}

void AGround::Init(int InSpriteId)
{
	SpriteId = InSpriteId;
	Sprite = CSprites::GetInstance()->Get(SpriteId);
}

void AGround::Render() const
{
	FVector2D Location = GetActorLocation();
	Sprite->Draw(Location.X, Location.Y);
}
