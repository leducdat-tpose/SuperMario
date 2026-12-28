#include "Platform.h"

#include "BoxComponent.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "BoundingBoxDraw.h"
#include "Sprites.h"
#include "Textures.h"

APlatform::APlatform()
{
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Tiles;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->bUseMinOffset = true;
	Box->AttachTo(GetRootComponent());
}

void APlatform::Init(float InCellWidth, float InCellHeight, int InLength, int InSpriteBegin, int InSpriteMiddle, int InSpriteEnd, bool bInHard)
{
	CellWidth = InCellWidth;
	CellHeight = InCellHeight;
	Length = InLength;
	SpriteIdBegin = InSpriteBegin;
	SpriteIdMiddle = InSpriteMiddle;
	SpriteIdEnd = InSpriteEnd;
	// The legacy box: l = x - cw / 2, t = y - ch / 2, r = l + cw * length, b = t + ch.
	float CellWidthDiv2 = CellWidth / 2;
	Box->MinOffset = FVector2D(-CellWidthDiv2, -(CellHeight / 2));
	Box->BoxSize = FVector2D(CellWidth * Length, CellHeight);
	Box->bOneWayTop = !bInHard;
}

void APlatform::RenderBoundingBox() const
{
	if (FRenderer::Get().GetIsDisplayBoundingBox() == -1) return;
	LPTEXTURE Texture = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	FBox2D B = Box->GetCollisionBox();
	RECT Rect;
	Rect.left = 0;
	Rect.top = 0;
	Rect.right = (int)B.Max.X - (int)B.Min.X;
	Rect.bottom = (int)B.Max.Y - (int)B.Min.Y;
	float CamX, CamY;
	FRenderer::Get().GetCamPos(CamX, CamY);
	FVector2D Location = GetActorLocation();
	float XX = Location.X - CellWidth / 2 + Rect.right / 2;
	FRenderer::Get().Draw(XX - CamX, Location.Y - CamY, Texture, nullptr, BBOX_ALPHA, Rect.right - 1, Rect.bottom - 1);
}

void APlatform::Render() const
{
	if (Length <= 0) return;
	FVector2D Location = GetActorLocation();
	float XX = Location.X;
	CSprites* Sprites = CSprites::GetInstance();
	Sprites->Get(SpriteIdBegin)->Draw(XX, Location.Y);
	XX += CellWidth;
	for (int i = 1; i < Length - 1; i++)
	{
		Sprites->Get(SpriteIdMiddle)->Draw(XX, Location.Y);
		XX += CellWidth;
	}
	if (Length > 1) Sprites->Get(SpriteIdEnd)->Draw(XX, Location.Y);
	RenderBoundingBox();
}
