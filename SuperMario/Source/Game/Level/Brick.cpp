#include "Brick.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coin.h"
#include "Coverage.h"
#include "GameClock.h"
#include "HiddenButton.h"
#include "ItemFactory.h"
#include "Koopas.h"
#include "ObjectPool.h"
#include "PlayScene.h"
#include "World.h"

ABrick::ABrick()
{
	RenderLayer = ERenderLayer::Blocks;
	Box->BoxSize = FVector2D(BRICK_BBOX_WIDTH, BRICK_BBOX_HEIGHT);
	Box->bBlocking = true;
	bCanScan = false;	// legacy IsCollidable 0
}

void ABrick::Init(int InType)
{
	Type = InType;
}

void ABrick::SetChangedToCoin(bool bInChanged)
{
	bChangedToCoin = bInChanged;
	Box->bCollisionEnabled = !bInChanged;	// while shown as a coin the brick has no collision
}

void ABrick::Tick(float DeltaMs)
{
	if (Type != TYPE_GOLD_BRICK) return;
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	CHiddenButton* HiddenButton = Scene != nullptr ? (CHiddenButton*)Scene->GetHiddenButton() : nullptr;
	if (HiddenButton != nullptr && HiddenButton->GetIsClicked() && HiddenButton->IsEnable() && !bChangedToCoin)
	{
		ChangeToCoin();
	}
	if ((FGameClock::NowMs() - ChangeToCoinStartMs > BRICK_CHANGE_TO_COIN_TIME) && bChangedToCoin)
	{
		ChangeBackToBrick();
	}
	MoveAndCollide(DeltaMs);
}

void ABrick::ChangeToCoin()
{
	COVERAGE("Brick.ChangeToCoin");
	ChangeToCoinStartMs = FGameClock::NowMs();
	SetChangedToCoin(true);
	FVector2D L = GetActorLocation();
	Coin = FItemFactory::SpawnBrickCoin(L.X, L.Y);
}

void ABrick::ChangeBackToBrick()
{
	COVERAGE("Brick.ChangeBackToBrick");
	// The coin stays in the world while the brick shows it (collecting it only hides it).
	ACoin* Shown = GetWorld()->ResolveAs<ACoin>(Coin);
	bool bCoinTaken = Shown != nullptr && Shown->IsCollected();
	if (Shown != nullptr) Shown->Destroy();
	Coin = FActorHandle();
	if (bCoinTaken) Destroy();
	SetChangedToCoin(false);
	ChangeToCoinStartMs = (unsigned long long)-1;
}

void ABrick::Render() const
{
	FVector2D L = GetActorLocation();
	CAnimations* Animations = CAnimations::GetInstance();
	if (Type == TYPE_GOLD_BRICK)
	{
		if (bChangedToCoin) return;
		Animations->Get(ID_ANI_GOLD_BRICK)->Render(L.X, L.Y);
	}
	else Animations->Get(ID_ANI_BRICK)->Render(L.X, L.Y);
}

// Moved from CHitBox::OnCollisionWithBrick (tail) and CKoopas::OnCollisionWithBrick (shell), by way of CBrick.
void ABrick::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type == EDamageType::Tail)
	{
		COVERAGE("HitBox.Brick");
		if (Type != TYPE_GOLD_BRICK) return;
		Destroy();
	}
	else if (Damage.Type == EDamageType::Shell)
	{
		COVERAGE("Koopas.Brick");
		if (Type != TYPE_GOLD_BRICK) return;
		if (Damage.CauserState == KOOPAS_STATE_HIDE_MOVING)
		{
			if (Damage.NormalX != 0) Destroy();
			CObjectPool::getInstance()->getEffectBreakBrick(Damage.CauserX, Damage.CauserY);
		}
	}
}
