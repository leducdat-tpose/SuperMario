#include "Portal.h"

#include "BoxComponent.h"
#include "Coverage.h"
#include "Define.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "PlatformerGameMode.h"
#include "PlayScene.h"
#include "BoundingBoxDraw.h"
#include "Textures.h"

APortal::APortal()
{
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Blocks;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->bBlocking = false;
	Box->bSymmetric = true;
	Box->AttachTo(GetRootComponent());
}

void APortal::Init(float Width, float Height)
{
	Box->BoxSize = FVector2D(Width, Height);
}

void APortal::Render() const
{
	// The legacy CPortal::RenderBoundingBox (always drawn).
	LPTEXTURE Texture = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	FBox2D B = Box->GetCollisionBox();
	int Right = (int)B.Max.X - (int)B.Min.X;
	int Bottom = (int)B.Max.Y - (int)B.Min.Y;
	float CamX, CamY;
	FRenderer::Get().GetCamPos(CamX, CamY);
	FVector2D L = GetActorLocation();
	FRenderer::Get().Draw(L.X - CamX, L.Y - CamY, Texture, nullptr, BBOX_ALPHA, Right - 1, Bottom - 1);
}

// Moved from CMario::OnCollisionWithPortal, by way of CPortal.
void APortal::OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Portal");
	if (!Player->HasFinishedLevel()) return;
	if (CPlayScene* Scene = CPlayScene::GetCurrent()) Scene->GetGameMode()->OpenNextLevel();
}
