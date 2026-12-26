#include "Teleport.h"

#include "BoxComponent.h"
#include "Coverage.h"
#include "Game.h"
#include "Define.h"
#include "LegacyDraw.h"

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
	DrawLegacyBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

void ATeleport::Teleport(IPlayer* Player, float PlayerX, float PlayerY)
{
	switch (CGame::GetInstance()->GetCurrentScene()->GetId())
	{
	case SCENE_1:
		if (2248 < PlayerX && PlayerX < 2280 && 72 < PlayerY && PlayerY < 104)
			Player->SetPlayerPosition(2104.0f, 480.0f);
		else if (2312 < PlayerX && PlayerX < 2344 && 448 < PlayerY && PlayerY < 472)
			Player->SetPlayerPosition(2328.0f, 352.0f);
		break;
	}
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
