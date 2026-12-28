#include "LuckyBox.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "ItemFactory.h"
#include "Koopas.h"
#include "PlayScene.h"
#include "PlayerTypes.h"

ALuckyBox::ALuckyBox()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("LuckyBox");
	RenderLayer = ERenderLayer::Blocks;
	Box->BoxSize = FVector2D(LUCKYBOX_BBOX_WIDTH, LUCKYBOX_BBOX_HEIGHT);
	Box->bBlocking = true;
	bCanScan = false;	// legacy IsCollidable 0
}

void ALuckyBox::Init(int InObjectSpawned)
{
	ObjectSpawned = InObjectSpawned;
	InitY = GetActorLocation().Y;
	SetState(LUCKYBOX_STATE_NORMAL);
}

void ALuckyBox::Tick(float DeltaMs)
{
	Velocity().Y += Accel.Y * DeltaMs;
	if ((State == LUCKYBOX_STATE_DEFLECT) && (FGameClock::NowMs() - FallStartMs > 100) && (GetActorLocation().Y - InitY >= 0))
	{
		SetState(LUCKYBOX_STATE_NORMAL);
	}
	MoveAndCollide(DeltaMs);
}

void ALuckyBox::OnNoCollision(float DeltaMs)
{
	FVector2D Location = GetActorLocation();
	Location.Y += Velocity().Y * DeltaMs;
	SetActorLocation(Location);
}

void ALuckyBox::SetState(int InState)
{
	State = InState;
	switch (State)
	{
	case LUCKYBOX_STATE_NORMAL:
		Accel.Y = 0;
		Velocity().Y = 0;
		break;
	case LUCKYBOX_STATE_DEFLECT:
		Accel.Y = LUCKYBOX_DEFLECT_GRAVITY;
		Velocity().Y = -LUCKYBOX_DEFLECT_SPEED;
		FallStartMs = FGameClock::NowMs();
		break;
	}
}

void ALuckyBox::Render() const
{
	FVector2D Location = GetActorLocation();
	{ Sprite->Play(bCollected ? "Collected" : "Idle"); Sprite->RenderAt(Location.X, Location.Y); }
}

void ALuckyBox::Bump()
{
	SetState(LUCKYBOX_STATE_DEFLECT);
}

void ALuckyBox::SpawnObject()
{
	COVERAGE("LuckyBox.Spawn");
	FVector2D L = GetActorLocation();
	switch (ObjectSpawned)
	{
	case OBJECT_TYPE_COIN: FItemFactory::SpawnBoxCoin(L.X, L.Y - 16); break;
	case OBJECT_TYPE_MUSHROOM: FItemFactory::SpawnMushroom(L.X, L.Y - 24, false); break;
	case OBJECT_TYPE_MUSHROOM_GREEN: FItemFactory::SpawnMushroom(L.X, L.Y - 16, true); break;
	case OBJECT_TYPE_SUPERLEAF: FItemFactory::SpawnSuperLeaf(L.X, L.Y - 16); break;
	}
}

// Moved from CKoopas::OnCollisionWithLuckyBox (shell, only while sliding), by way of CLuckyBox.
void ALuckyBox::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type != EDamageType::Shell) return;
	COVERAGE("Koopas.LuckyBox");
	if (Damage.CauserState == KOOPAS_STATE_HIDE_MOVING)
	{
		Bump();
		if (!bCollected)
		{
			IPlayer* Player = CPlayScene::GetCurrentPlayer();
			if (Player == nullptr)
			{
				DebugOut(L"[ERROR] Collect coin in Koopas\n");
				return;
			}
			switch (ObjectSpawned)
			{
			case OBJECT_TYPE_COIN:
				Player->CollectCoin();
				break;
			default:
				if (Player->GetLevel() == MARIO_LEVEL_SMALL || Player->GetLevel() == MARIO_LEVEL_RACCOON)
					ObjectSpawned = OBJECT_TYPE_MUSHROOM;
				else
					ObjectSpawned = OBJECT_TYPE_SUPERLEAF;
				break;
			}
			bCollected = true;
			SpawnObject();
		}
	}
}

// Moved from CMario::OnCollisionWithLuckybox (the player hits the box from below), by way of CLuckyBox.
void ALuckyBox::OnBumpedByPlayer(IPlayer* Player, const FHitInfo& Hit)
{
	if (Hit.NormalY <= 0) return;
	Bump();
	if (!bCollected)
	{
		COVERAGE("Mario.Luckybox.Open");
		switch (ObjectSpawned)
		{
		case OBJECT_TYPE_COIN:
			Player->CollectCoin();
			break;
		default:
			if (Player->GetLevel() == MARIO_LEVEL_SMALL) ObjectSpawned = OBJECT_TYPE_MUSHROOM;
			else if (Player->GetLevel() == MARIO_LEVEL_BIG) ObjectSpawned = OBJECT_TYPE_SUPERLEAF;
			else if (Player->GetLevel() == MARIO_LEVEL_RACCOON) ObjectSpawned = OBJECT_TYPE_MUSHROOM_GREEN;
			break;
		}
		bCollected = true;
		SpawnObject();
	}
}
