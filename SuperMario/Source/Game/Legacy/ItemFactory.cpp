#include "ItemFactory.h"

#include "Coin.h"
#include "Mushroom.h"
#include "SuperLeaf.h"
#include "PlayScene.h"
#include "debug.h"

// Adds Item to the current play scene; logs and frees it when there is none.
static CGameObject* AddToScene(CGameObject* Item, const wchar_t* What)
{
	CPlayScene* playScene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	if (playScene == nullptr)
	{
		DebugOut(L"[ERROR] Can't spawn %s: no play scene\n", What);
		delete Item;
		return nullptr;
	}
	playScene->AddObject(Item);
	return Item;
}

CGameObject* FItemFactory::SpawnBoxCoin(float X, float Y) { return AddToScene(new CCoin(X, Y, true), L"coin"); }
CGameObject* FItemFactory::SpawnMushroom(float X, float Y, bool bGreen) { return AddToScene(new CMushroom(X, Y, bGreen), L"mushroom"); }
CGameObject* FItemFactory::SpawnSuperLeaf(float X, float Y) { return AddToScene(new CSuperLeaf(X, Y), L"superleaf"); }

CCoin* FItemFactory::SpawnBrickCoin(float X, float Y)
{
	CCoin* Coin = new CCoin(X, Y);
	Coin->SetOwnedByBrick();
	return static_cast<CCoin*>(AddToScene(Coin, L"brick coin"));
}
