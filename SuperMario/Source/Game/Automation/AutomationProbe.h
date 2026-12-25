#pragma once

#include "Actor.h"
#include "TimerManager.h"

/*
	AAutomationProbe - a test actor for the new framework, spawned by the automation action
	"spawnprobe <x> <y> [lifetimeMs]". It exercises the engine inside the real game loop:
		- moves right in DuringPhysics,
		- carries a marker component attached above it (follows through the attachment),
		- spawns one child probe on its first tick (deferred spawn during a tick),
		- destroys itself with a world timer after its lifetime (deferred destroy, EndPlay).
	Drawn as translucent boxes in the Effects layer.
*/
class AAutomationProbe : public AActor
{
public:
	AAutomationProbe();

	void BeginPlay() override;
	void EndPlay(EEndPlayReason Reason) override;
	void Tick(float DeltaMs) override;
	void Render() const override;

	float LifetimeMs = 600.0f;
	float SpeedPxPerMs = 0.05f;
	bool bSpawnChild = true;

private:
	USceneComponent* Marker = nullptr;
	FTimerHandle LifetimeTimer;
	int TickCount = 0;
};
