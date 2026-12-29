#pragma once

#include "Actor.h"
#include "EngineTypes.h"

class AIntroSceneEntity;

#define OPTION_CONTINUE	100
#define OPTION_END			200

/*
	AOverGameMenu - the game over menu on the world map: continue or end (moved from the legacy
	COverGameMenu). Shown while the game over flag (UGameInstance) is set; the keys choose (ChooseOption) and
	confirm (RunOption). Its selection arrow is an AIntroSceneEntity spawned with it (the legacy id
	order) that takes its place in the order at the menu's first tick, where the legacy menu added
	it to the scene list.

	The world does not draw it: the HUD calls DrawMenu over its tint (AHud::Render), so the menu and
	its arrow stay bright over the darkened map: map, menu, arrow, HUD bar. A level with this menu
	needs a Hud, or the menu is never drawn (only the world map has one, with its Hud).
	Unlike before, the menu is over every world actor, including the map's entry curtain
	(SceneFadeIn): in normal play the renderer's fade-in (FRenderer::DrawFade) still covers it.
*/
class AOverGameMenu : public AActor
{
public:
	AOverGameMenu();
	// Right after spawning (the legacy constructor): spawns the arrow, disabled.
	void Init();

	void Tick(float DeltaMs) override;
	bool IsDebugEnabled() const override { return bEnabled; }
	bool IsShown() const;
	// The menu and its arrow (the HUD calls it while IsShown).
	void DrawMenu() const;

	void ChooseOption(int InOption);
	void RunOption();

private:
	AIntroSceneEntity* GetSelectOption() const;

	int Option = OPTION_CONTINUE;
	bool bEnabled = false;
	bool bSelectOptionAdded = false;
	FActorHandle SelectOption;
};
