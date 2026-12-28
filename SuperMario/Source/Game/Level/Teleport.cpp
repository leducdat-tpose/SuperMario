#include "Teleport.h"

#include "BoxComponent.h"
#include "Coverage.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "Define.h"
#include "BoundingBoxDraw.h"

ATeleport::ATeleport()
{
	bCanEverTick = false;	// the legacy Update was empty
	RenderLayer = ERenderLayer::Blocks;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->BoxSize = FVector2D(TELEPORT_BBOX_WIDTH, TELEPORT_BBOX_HEIGHT);
	Box->bBlocking = false;
	Box->AttachTo(GetRootComponent());
}

void ATeleport::Render() const
{
	DrawBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

void ATeleport::Teleport(IPlayer* Player, float PlayerX, float PlayerY)
{
	if (!bHasDestination) return;
	if (Window.Min.X < PlayerX && PlayerX < Window.Max.X && Window.Min.Y < PlayerY && PlayerY < Window.Max.Y)
		Player->SetPlayerPosition(To.X, To.Y);
}

// Moved from CMario::OnCollisionWithTeleport, by way of CTeleport.
void ATeleport::OnPlayerTouch(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Teleport");
	if (Player->IsSitting())
	{
		Teleport(Player, Player->GetPlayerX(), Player->GetPlayerY());
		Player->SetInSecretRoom(true);
	}
	else if (Player->IsInSecretRoom())
	{
		Teleport(Player, Player->GetPlayerX(), Player->GetPlayerY());
		Player->SetInSecretRoom(false);
	}
}
