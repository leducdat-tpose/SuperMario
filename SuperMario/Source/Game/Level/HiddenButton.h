#pragma once

#include "Actor.h"
#include "EngineTypes.h"
#include "GameplayInterfaces.h"

class UBoxComponent;
class ACheckFall;

#define HIDDENBUTTON_UNENABLE_TIME 4000
#define HIDDENBUTTON_WIDTH 16
#define HIDDENBUTTON_BBOX_WIDTH 16
#define HIDDENBUTTON_BBOX_HEIGHT 16

/*
	AHiddenButton - the P switch hidden under a brick (moved from the legacy CHiddenButton, same
	behaviour and state-log values). It starts disabled (not drawn, no collision) with a sensor that
	falls from its place; once the sensor has fallen 10 px (the brick above is gone) the button is
	enabled. Pressed by the player (IPressable) it turns the gold bricks into coins and disables itself
	HIDDENBUTTON_UNENABLE_TIME ms later. Like the koopa it takes its list place after its sensor.
*/
class AHiddenButton : public AActor, public IPressable
{
public:
	AHiddenButton();
	// Right after spawning (the legacy constructor): spawns the sensor.
	void Init();

	void Tick(float DeltaMs) override;
	void Render() const override;
	bool IsDebugEnabled() const override { return bEnabled; }

	bool IsClicked() const { return bClicked; }
	bool IsEnabled() const { return bEnabled; }

	// IPressable
	void OnPressed(IPlayer* Player, const FHitInfo& Hit) override;
	void OnTouched(IPlayer* Player, const FHitInfo& Hit) override;

private:
	void SetEnabled(bool bInEnabled);
	void SetClicked();
	void UpdateCheckFall();
	ACheckFall* GetCheckFall() const;

	UBoxComponent* Box = nullptr;
	bool bEnabled = false;
	bool bClicked = false;
	unsigned long long UnenableStartMs = (unsigned long long)-1;
	FActorHandle CheckFall;

	// What it looks like (Content/Flipbooks/HiddenButton).
	class UFlipbookComponent* Sprite = nullptr;
};
