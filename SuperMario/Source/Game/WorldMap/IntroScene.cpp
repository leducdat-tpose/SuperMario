#include "IntroScene.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "AssetIDs.h"
#include "Sprites.h"

// Drawn by order key among the world actors, where the legacy list had them.
AIntroScene::AIntroScene()
{
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Background;
}

void AIntroScene::Render() const
{
	FVector2D Location = GetActorLocation();
	if (MapId == 1) CSprites::GetInstance()->Get(ID_SPRITE_MAP_1)->Draw(Location.X, Location.Y);
	else CSprites::GetInstance()->Get(ID_SPRITE_MAP_TITLE)->Draw(Location.X, Location.Y);
}

AIntroSceneEntity::AIntroSceneEntity()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("WorldMap");
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Background;
}

void AIntroSceneEntity::Render() const
{
	if (!bDrawnByOwner) DrawNow();
}

void AIntroSceneEntity::DrawNow() const
{
	if (!bEnabled) return;
	FVector2D Location = GetActorLocation();
	const char* AniId = "Scene1Entity";
	if (Type == ENTITY_TYPE_HELP_MESSAGE) AniId = "Scene1HelpMessage";
	else if (Type == ENTITY_TYPE_SELECT_OPTION) AniId = "SelectOption";
	else if (Type == ENTITY_TYPE_FINISH_MARK)
	{
		CSprites::GetInstance()->Get(ID_SPRITE_FINISH_SCENE)->Draw(Location.X, Location.Y);
		return;
	}
	if (Type == ENTITY_TYPE_NUMBER_VERSION_3) AniId = "SceneTitleNumber3";
	{ Sprite->Play(AniId); Sprite->RenderAt(Location.X, Location.Y); }
}
