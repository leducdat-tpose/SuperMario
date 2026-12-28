#include "AutomationProbe.h"

#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "BoundingBoxDraw.h"
#include "Log.h"
#include "Textures.h"
#include "World.h"

AAutomationProbe::AAutomationProbe()
{
	bAlwaysTick = true;	// test actor: not bound to the legacy update range
	TickGroup = ETickGroup::DuringPhysics;
	RenderLayer = ERenderLayer::Effects;
	Marker = CreateComponent<USceneComponent>("Marker");
	Marker->AttachTo(GetRootComponent(), FVector2D(0.0f, -20.0f));
}

void AAutomationProbe::BeginPlay()
{
	AActor::BeginPlay();
	FVector2D Location = GetActorLocation();
	LOG(LogProbe, Display, "%s begin at %.1f,%.1f", GetName().c_str(), Location.X, Location.Y);
	GetWorld()->GetTimerManager().SetTimer(LifetimeTimer, [this]() { Destroy(); }, LifetimeMs, false, this);
}

void AAutomationProbe::EndPlay(EEndPlayReason Reason)
{
	FVector2D Location = GetActorLocation();
	LOG(LogProbe, Display, "%s end at %.1f,%.1f (%s) after %d ticks", GetName().c_str(), Location.X, Location.Y,
		Reason == EEndPlayReason::Destroyed ? "destroyed" : "world torn down", TickCount);
	AActor::EndPlay(Reason);
}

void AAutomationProbe::Tick(float DeltaMs)
{
	TickCount++;
	SetActorLocation(GetActorLocation() + FVector2D(SpeedPxPerMs * DeltaMs, 0.0f));

	if (bSpawnChild && TickCount == 1)
	{
		AAutomationProbe* Child = GetWorld()->SpawnActor<AAutomationProbe>(GetActorLocation() + FVector2D(0.0f, 24.0f));
		Child->SetName(GetName() + ".child");
		Child->bSpawnChild = false;
		Child->LifetimeMs = LifetimeMs * 0.5f;
		Child->SpeedPxPerMs = -SpeedPxPerMs;
	}
}

void AAutomationProbe::Render() const
{
	LPTEXTURE Box = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	if (Box == nullptr) return;

	float CamX, CamY;
	FRenderer::Get().GetCamPos(CamX, CamY);

	// Same drawing as DrawBoundingBox: centre position, screen space.
	RECT Body = { 0, 0, 16, 16 };
	FVector2D Location = GetActorLocation();
	FRenderer::Get().Draw(Location.X - CamX, Location.Y - CamY, Box, &Body, 0.8f);

	RECT Small = { 0, 0, 6, 6 };
	FVector2D MarkerLocation = Marker->GetWorldLocation();
	FRenderer::Get().Draw(MarkerLocation.X - CamX, MarkerLocation.Y - CamY, Box, &Small, 0.8f);
}
