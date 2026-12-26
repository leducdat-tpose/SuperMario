#pragma once

#include "Actor.h"
#include "TimerManager.h"

class UBoxComponent;
class UPlatformerMovementComponent;

/*
	ATestRunner - a test character for the new framework, spawned by the automation action
	"spawnrunner <x> <y> [direction]". It walks with UPlatformerMovementComponent (Mario's walking
	constants), jumps every JumpIntervalMs, and collides with the legacy level (ground, platforms,
	blocks) through the collision bridge. Drawn as its collision box.
*/
class ATestRunner : public AActor
{
public:
	ATestRunner();

	void BeginPlay() override;
	void Tick(float DeltaMs) override;
	void Render() const override;
	FVector2D GetDebugVelocity() const override;
	void SetDebugVelocity(const FVector2D& Velocity) override;

	float Direction = 1.0f;
	float JumpIntervalMs = 800.0f;

	UPlatformerMovementComponent* GetMovement() const { return Movement; }

private:
	UBoxComponent* Box = nullptr;
	UPlatformerMovementComponent* Movement = nullptr;
	FTimerHandle JumpTimer;
	bool bWasOnGround = false;
	int Landings = 0;
};
