#include "RandomGadget.h"

#include <random>

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "DataManager.h"
#include "Game.h"
#include "GameClock.h"
#include "LegacyDraw.h"

ARandomGadget::ARandomGadget()
{
	RenderLayer = ERenderLayer::Items;
	Box->BoxSize = FVector2D(RANDOMGADGET_BBOX_WIDTH, RANDOMGADGET_BBOX_HEIGHT);
	bCanScan = false;	// legacy IsCollidable 0
}

void ARandomGadget::Tick(float DeltaMs)
{
	Velocity().Y += Accel.Y * DeltaMs;
	if (Collected != 0 && FGameClock::NowMs() - DeleteStartMs > RANDOMGADGET_EXIST_TIME)
	{
		Destroy();	// like the legacy Delete(): Process below then does nothing
	}
	MoveAndCollide(DeltaMs);
}

void ARandomGadget::OnNoCollision(float DeltaMs)
{
	FVector2D L = GetActorLocation();
	L.Y += Velocity().Y * DeltaMs;
	SetActorLocation(L);
}

void ARandomGadget::Render() const
{
	FVector2D L = GetActorLocation();
	CAnimations::GetInstance()->Get(ID_ANI_RANDOMGADGET + Collected)->Render(L.X, L.Y);
	DrawLegacyBoundingBox(L, Box->GetCollisionBox());
}

void ARandomGadget::CollectGadget()
{
	if (Collected != 0) return;
	// Random 1 to 3, seeded from game time: varies between plays, but a scripted run (virtual clock)
	// always gets the same card.
	std::mt19937 Generator((unsigned int)FGameClock::NowMs());
	std::uniform_int_distribution<int> Distribution(1, 3);
	Collected = Distribution(Generator) * 10;
	Accel.Y = RANDOMGADGET_GRAVITY;
	DeleteStartMs = FGameClock::NowMs();
	CDataManager::getInstance()->SetIsFinishStage(CGame::GetInstance()->GetCurrentScene()->GetId(), true);
	CDataManager::getInstance()->UpdateGadget(Collected);
}

// Moved from CMario::OnCollisionWithRandomGadget, by way of CRandomGadget.
void ARandomGadget::OnPickedUp(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.RandomGadget");
	CollectGadget();
	Player->FinishLevel();
}
