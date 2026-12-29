#pragma once

#include <string>
#include <vector>

#include "Actor.h"
#include "Sprites.h"

/*
	AHud - the status bar: world, lives, points, coins, power meter, cards, time, and the pause
	sign (moved from the legacy CPlayer, same behaviour). The time is the level clock of the game
	state (APlatformerGameState). The progress comes from UPlatformerGameInstance's OnProgressChanged
	and OnCardsChanged (bound from BeginPlay to EndPlay), not from reading it every step.

	Menu overlays: while paused, or while the level's game over menu is shown, the screen behind the
	HUD is darkened (bMenuTint) and the pause sign or the game over menu (AOverGameMenu::DrawMenu) is
	drawn over it. The tint is off in automation runs (UGameEngine, unless --overlay), so their
	screenshots do not depend on it.

	Not ticked by the world: the scene updates it once per step after the world (UpdateHud, also
	while paused) and draws it last, over everything, as before.
*/
class AHud : public AActor
{
public:
	AHud();
	// Right after spawning (the legacy constructor): reads the sprites and the current data.
	void Init();

	void UpdateHud(float DeltaMs);
	void Render() const override;

	// Darken the screen behind the pause sign and the game over menu.
	static bool bMenuTint;
	static constexpr float MenuTintAlpha = 0.5f;

protected:
	void BeginPlay() override;
	void EndPlay(EEndPlayReason Reason) override;

private:
	void OnProgressChanged();
	void OnCardsChanged();

	LPSPRITE Sprite = nullptr;
	LPSPRITE PauseGameSprite = nullptr;
	std::string Information;
	float MarioSpeedSub = 0;
	int IdWorld = 0;
	int Coin = 0;
	int Life = 0;
	int Point = 0;
	std::vector<int> GadgetsList;
	std::vector<LPSPRITE> MarioSpeed;
	std::vector<LPSPRITE> GadgetsSprite;
};
