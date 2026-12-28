#include "IntroScene.h"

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
	bCanEverTick = false;
	RenderLayer = ERenderLayer::Background;
}

void AIntroSceneEntity::Render() const
{
	if (!bEnabled) return;
	FVector2D Location = GetActorLocation();
	int AniId = ID_ANI_INTRO_SCENE_1_ENTITY;
	if (Type == ENTITY_TYPE_HELP_MESSAGE) AniId = ID_ANI_INTRO_SCENE_1_HELP_MESSAGE;
	else if (Type == ENTITY_TYPE_SELECT_OPTION) AniId = ID_ANI_SELECT_OPTION;
	else if (Type == ENTITY_TYPE_FINISH_MARK)
	{
		CSprites::GetInstance()->Get(ID_SPRITE_FINISH_SCENE)->Draw(Location.X, Location.Y);
		return;
	}
	if (Type == ENTITY_TYPE_NUMBER_VERSION_3) AniId = ID_ANI_INTRO_SCENE_TITLE_NUMBER_3;
	CAnimations::GetInstance()->Get(AniId)->Render(Location.X, Location.Y);
}
