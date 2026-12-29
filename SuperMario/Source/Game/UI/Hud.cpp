#include "Hud.h"

#include <ctime>

#include "AssetIDs.h"
#include "DataManager.h"
#include "Define.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "PlayerCharacter.h"
#include "PlatformerGameMode.h"
#include "Level.h"
#include "OverGameMenu.h"

bool AHud::bMenuTint = true;

AHud::AHud()
{
	bCanEverTick = false;
	RenderLayer = ERenderLayer::HUD;
}

void AHud::Init()
{
	CSprites* Sprites = CSprites::GetInstance();
	Information = "";
	Sprite = Sprites->Get(ID_SPRITE_PLAYER_STATUS);
	PauseGameSprite = Sprites->Get(ID_SPRITE_PAUSE_GAME);
	MarioSpeedSub = (float)(MARIO_RUNNING_SPEED - MARIO_WALKING_SPEED) / 8;
	for (int i = 1; i < 9; i++) MarioSpeed.push_back(Sprites->Get(ID_SPRITE_MARIO_SPEED + i * 10));
	OnCardsChanged();	// also reads the progress
}

void AHud::BeginPlay()
{
	AActor::BeginPlay();
	CDataManager* Data = CDataManager::getInstance();
	Data->OnProgressChanged.AddMember(this, &AHud::OnProgressChanged);
	Data->OnCardsChanged.AddMember(this, &AHud::OnCardsChanged);
	OnCardsChanged();	// anything that changed between Init and now
}

void AHud::EndPlay(EEndPlayReason Reason)
{
	CDataManager* Data = CDataManager::getInstance();
	Data->OnProgressChanged.RemoveAll(this);
	Data->OnCardsChanged.RemoveAll(this);
	AActor::EndPlay(Reason);
}

void AHud::OnProgressChanged()
{
	CDataManager::getInstance()->GetData(IdWorld, Coin, Life, Point, GadgetsList);
}

void AHud::OnCardsChanged()
{
	OnProgressChanged();
	GadgetsSprite.clear();
	for (int i = 0; i < 3; i++) GadgetsSprite.push_back(CSprites::GetInstance()->Get(ID_SPRITE_GADGET + GadgetsList[i]));
}

void AHud::UpdateHud(float DeltaMs)
{
	ULevel* Scene = ULevel::GetCurrent();
	APlayerCharacter* Mario = Scene != nullptr ? Scene->GetPlayerCharacter() : nullptr;
	if (Mario != nullptr && Mario->GetState() != MARIO_STATE_DIE && Scene->GetGameMode()->CountsLevelTime() && UGameInstance::Get().GetIsPauseGame() == -1)
		Time += (int)DeltaMs;
	int RemainTime = DEFAULT_TIME_PLAY - Time / CLOCKS_PER_SEC;
	CDataManager::getInstance()->UpdatePlayTime(Time / CLOCKS_PER_SEC);
	if (RemainTime <= 0)
	{
		RemainTime = 0;
		if (Mario != nullptr) Mario->SetState(MARIO_STATE_DIE);
	}
	std::string PointStr = std::to_string(Point);
	while (PointStr.length() < 7) PointStr = "0" + PointStr;
	std::string TimeStr = std::to_string(RemainTime);
	while (TimeStr.length() < 3) TimeStr = "0" + TimeStr;
	std::string WorldStr = std::to_string(IdWorld);
	std::string LifeStr = std::to_string(Life);
	std::string CoinStr = std::to_string(Coin);
	while (CoinStr.length() < 2) CoinStr = "0" + CoinStr;

	Information = "                         " + WorldStr + "                             " + CoinStr + "\n";
	Information += "                         " + LifeStr + " " + PointStr + "       " + TimeStr + "\n";
}

void AHud::Render() const
{
	ULevel* Scene = ULevel::GetCurrent();
	APlayerCharacter* Mario = Scene != nullptr ? Scene->GetPlayerCharacter() : nullptr;
	FVector2D Location = GetActorLocation();
	float PosHudX = Location.X, PosHudY = Location.Y;
	const bool bPaused = UGameInstance::Get().GetIsPauseGame() == 1;
	AOverGameMenu* Menu = Scene != nullptr ? Scene->GetGameOverMenu() : nullptr;
	const bool bMenuShown = Menu != nullptr && Menu->IsShown();
	if (bMenuTint && (bPaused || bMenuShown)) FRenderer::Get().DrawScreenTint(MenuTintAlpha);
	if (bMenuShown) Menu->DrawMenu();
	Sprite->Draw(PosHudX, PosHudY, 10);
	if (bPaused) PauseGameSprite->Draw((VIEW_WIDTH - 20) / 2, PosHudY - 120, 10);
	int SpeedIndex = Mario != nullptr ? (int)((Mario->GetSpeedX() - MARIO_WALKING_SPEED) / MarioSpeedSub) - 1 : 0;
	if (SpeedIndex < 0) SpeedIndex = 0;
	MarioSpeed[SpeedIndex]->Draw(PosHudX - 31, PosHudY - 4, 10);
	for (int i = 0; i < 3; i++) GadgetsSprite[i]->Draw(PosHudX + 52 + i * 26, PosHudY, 10);
	RECT Rect;
	SetRect(&Rect, 0, 175, SCREEN_WIDTH, SCREEN_HEIGHT);
	if (FRenderer::Get().GetFont() != NULL)
		FRenderer::Get().GetFont()->DrawTextA(FRenderer::Get().GetSpriteHandler(), Information.c_str(), -1, &Rect, DT_LEFT, D3DXCOLOR(255 / 255, 255 / 255, 255 / 255, 100));
}
