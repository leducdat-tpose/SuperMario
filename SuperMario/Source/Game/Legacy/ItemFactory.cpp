#include "ItemFactory.h"

#include "Coin.h"
#include "Mushroom.h"
#include "SuperLeaf.h"
#include "FireBall.h"
#include "PlayScene.h"
#include "World.h"
#include "debug.h"

static CPlayScene* GetPlayScene()
{
	return dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
}

// Adds Item to the current play scene; logs and frees it when there is none.
static CGameObject* AddToScene(CGameObject* Item, const wchar_t* What)
{
	CPlayScene* playScene = GetPlayScene();
	if (playScene == nullptr)
	{
		DebugOut(L"[ERROR] Can't spawn %s: no play scene\n", What);
		delete Item;
		return nullptr;
	}
	playScene->AddObject(Item);
	return Item;
}

UWorld* FItemFactory::GetPlayWorld()
{
	CPlayScene* playScene = GetPlayScene();
	return playScene != nullptr ? playScene->GetWorld() : nullptr;
}

void FItemFactory::SpawnBoxCoin(float X, float Y)
{
	UWorld* World = GetPlayWorld();
	if (World == nullptr) { DebugOut(L"[ERROR] Can't spawn coin: no play scene\n"); return; }
	World->SpawnActor<ACoin>(FVector2D(X, Y))->InitFromLuckyBox();
}

void FItemFactory::SpawnMushroom(float X, float Y, bool bGreen)
{
	UWorld* World = GetPlayWorld();
	if (World == nullptr) { DebugOut(L"[ERROR] Can't spawn mushroom: no play scene\n"); return; }
	World->SpawnActor<AMushroom>(FVector2D(X, Y))->Init(bGreen);
}

void FItemFactory::SpawnSuperLeaf(float X, float Y)
{
	UWorld* World = GetPlayWorld();
	if (World == nullptr) { DebugOut(L"[ERROR] Can't spawn superleaf: no play scene\n"); return; }
	World->SpawnActor<ASuperLeaf>(FVector2D(X, Y))->Init();
}

void FItemFactory::SpawnFireBall(float X, float Y, float DistanceX, float DistanceY)
{
	UWorld* World = GetPlayWorld();
	if (World == nullptr) { DebugOut(L"[ERROR] Can't spawn fireball: no play scene\n"); return; }
	World->SpawnActor<AFireBall>(FVector2D(X, Y))->Init(DistanceX, DistanceY);
}

FActorHandle FItemFactory::SpawnBrickCoin(float X, float Y)
{
	UWorld* World = GetPlayWorld();
	if (World == nullptr) { DebugOut(L"[ERROR] Can't spawn brick coin: no play scene\n"); return FActorHandle(); }
	ACoin* Coin = World->SpawnActor<ACoin>(FVector2D(X, Y));
	Coin->SetOwnedByBrick();
	return Coin->GetHandle();
}
