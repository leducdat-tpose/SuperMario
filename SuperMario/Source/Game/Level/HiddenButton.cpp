#include "HiddenButton.h"
#include "FlipbookComponent.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "CheckFall.h"
#include "Coverage.h"
#include "DebugIds.h"
#include "GameClock.h"
#include "BoundingBoxDraw.h"
#include "World.h"
#include "debug.h"

AHiddenButton::AHiddenButton()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("HiddenButton");
	RenderLayer = ERenderLayer::Blocks;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->BoxSize = FVector2D(HIDDENBUTTON_BBOX_WIDTH, HIDDENBUTTON_BBOX_HEIGHT);
	Box->bBlocking = false;
	Box->AttachTo(GetRootComponent());
	SetEnabled(false);
}

void AHiddenButton::Init()
{
	FVector2D L = GetActorLocation();
	CheckFall = SpawnCheckFall(L.X, L.Y, HIDDENBUTTON_BBOX_WIDTH / 2, HIDDENBUTTON_BBOX_HEIGHT / 2);
	if (ACheckFall* Sensor = GetCheckFall()) Sensor->SetEnabled(true);
	else DebugOut(L"[ERROR] Can't spawn check fall from HiddenButton!");
	// The legacy button entered the scene list after its checkfall: take that place in the order.
	SetOrderKey(FDebugIds::OrderKeyAfterLastId());
}

ACheckFall* AHiddenButton::GetCheckFall() const
{
	return GetWorld() != nullptr ? GetWorld()->ResolveAs<ACheckFall>(CheckFall) : nullptr;
}

void AHiddenButton::SetEnabled(bool bInEnabled)
{
	bEnabled = bInEnabled;
	Box->bCollisionEnabled = bInEnabled;	// a disabled legacy object was no collision target
}

void AHiddenButton::Tick(float DeltaMs)
{
	UpdateCheckFall();
	if (bEnabled && bClicked)
	{
		if (FGameClock::NowMs() - UnenableStartMs > HIDDENBUTTON_UNENABLE_TIME)
		{
			SetEnabled(false);
			UnenableStartMs = (unsigned long long)-1;
		}
	}
	// The legacy Process did nothing for it: it does not scan and never moves.
}

void AHiddenButton::UpdateCheckFall()
{
	ACheckFall* Sensor = GetCheckFall();
	if (Sensor == nullptr || !Sensor->IsEnabled()) return;
	if (Sensor->GetY() - GetActorLocation().Y > 10.0f)
	{
		Sensor->SetEnabled(false);
		SetEnabled(true);
	}
}

void AHiddenButton::SetClicked()
{
	if (bClicked) return;
	bClicked = true;
	UnenableStartMs = FGameClock::NowMs();
}

void AHiddenButton::Render() const
{
	if (!bEnabled) return;
	FVector2D L = GetActorLocation();
	{ Sprite->Play(bClicked ? "Clicked" : "Idle"); Sprite->RenderAt(L.X, L.Y); }
	DrawBoundingBox(L, Box->GetCollisionBox());
}

// Moved from CMario::OnCollisionWithHiddenButton (pressed when the player lands on it), by way of CHiddenButton.
void AHiddenButton::OnPressed(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.HiddenButton");
	SetClicked();
}

void AHiddenButton::OnTouched(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.HiddenButton");
}
