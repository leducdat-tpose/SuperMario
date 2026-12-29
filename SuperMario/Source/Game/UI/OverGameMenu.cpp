#include "OverGameMenu.h"

#include "AssetIDs.h"
#include "PlatformerGameInstance.h"
#include "DebugIds.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "IntroScene.h"
#include "PlatformerGameMode.h"
#include "Level.h"
#include "Sprites.h"
#include "World.h"

AOverGameMenu::AOverGameMenu()
{
	RenderLayer = ERenderLayer::Background;	// drawn by order key, see AIntroScene
}

void AOverGameMenu::Init()
{
	FVector2D Location = GetActorLocation();
	AIntroSceneEntity* Arrow = GetWorld()->SpawnActor<AIntroSceneEntity>(FVector2D(Location.X - 15, Location.Y + 12));
	Arrow->Init(ENTITY_TYPE_SELECT_OPTION);
	Arrow->SetEnabled(false);
	Arrow->SetDrawnByOwner(true);
	SelectOption = Arrow->GetHandle();
}

AIntroSceneEntity* AOverGameMenu::GetSelectOption() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<AIntroSceneEntity>(SelectOption) : nullptr;
}

void AOverGameMenu::Tick(float DeltaMs)
{
	AIntroSceneEntity* Arrow = GetSelectOption();
	if (!bSelectOptionAdded)
	{
		// The legacy menu added its arrow to the scene list here: that list position is its order.
		if (Arrow != nullptr) Arrow->SetOrderKey(FDebugIds::OrderKeyAfterLastId());
		bSelectOptionAdded = true;
	}
	if (!bEnabled && UGameInstance::Get().GetIsGameOver() == 1)
	{
		if (Arrow != nullptr) Arrow->SetEnabled(true);
		bEnabled = true;
	}
}

bool AOverGameMenu::IsShown() const
{
	return UGameInstance::Get().GetIsGameOver() == 1;
}

void AOverGameMenu::DrawMenu() const
{
	FVector2D Location = GetActorLocation();
	CSprites::GetInstance()->Get(ID_SPRITE_GAMEOVER_MENU)->Draw(Location.X, Location.Y);
	if (AIntroSceneEntity* Arrow = GetSelectOption()) Arrow->DrawNow();
}

void AOverGameMenu::ChooseOption(int InOption)
{
	Option = InOption;
	FVector2D Location = GetActorLocation();
	if (AIntroSceneEntity* Arrow = GetSelectOption())
	{
		if (Option == OPTION_END) Arrow->SetActorLocation(FVector2D(Location.X - 15, Location.Y + 20));
		else Arrow->SetActorLocation(FVector2D(Location.X - 15, Location.Y + 12));
	}
}

void AOverGameMenu::RunOption()
{
	if (AIntroSceneEntity* Arrow = GetSelectOption()) Arrow->SetEnabled(false);
	bEnabled = false;
	UPlatformerGameInstance::Get().ResetProgress();
	UGameInstance::Get().SetIsGameOver(-1);
	ULevel* Scene = ULevel::GetCurrent();
	if (Scene != nullptr) Scene->ResetCurrentIdPath();
	if (Option == OPTION_END && Scene != nullptr) Scene->GetGameMode()->OpenNextLevel();
}
