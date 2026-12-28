#include "TestRunner.h"

#include "BoxComponent.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "BoundingBoxDraw.h"
#include "Log.h"
#include "PlatformerMovementComponent.h"
#include "Textures.h"
#include "World.h"

// Mario's walking constants (Mario.h), so the runner moves like walking Mario.
static constexpr float RunnerWalkSpeed = 0.1f;		// MARIO_WALKING_SPEED
static constexpr float RunnerWalkAccel = 0.0002f;	// MARIO_ACCEL_WALK_X

ATestRunner::ATestRunner()
{
	bAlwaysTick = true;	// test actor: not bound to the legacy update range
	TickGroup = ETickGroup::PrePhysics;	// decide input before the movement component moves (DuringPhysics)
	RenderLayer = ERenderLayer::Player;
	Box = CreateComponent<UBoxComponent>("Box");
	Box->BoxSize = FVector2D(14.0f, 24.0f);	// MARIO_BIG_BBOX
	Box->AttachTo(GetRootComponent());
	Movement = CreateComponent<UPlatformerMovementComponent>("Movement");
	Movement->UpdatedBox = Box;
}

void ATestRunner::BeginPlay()
{
	AActor::BeginPlay();
	GetWorld()->GetTimerManager().SetTimer(JumpTimer, [this]()
	{
		if (Movement->Jump()) LOG(LogRunner, Display, "%s jumps at %.1f,%.1f", GetName().c_str(), GetActorLocation().X, GetActorLocation().Y);
	}, JumpIntervalMs, true, this);
}

void ATestRunner::Tick(float DeltaMs)
{
	Movement->SetMoveInput(Direction, RunnerWalkSpeed, RunnerWalkAccel);
	bool bOnGround = Movement->IsMovingOnGround();
	if (bOnGround && !bWasOnGround)
	{
		Landings++;
		LOG(LogRunner, Display, "%s landed (%d) at %.1f,%.1f", GetName().c_str(), Landings, GetActorLocation().X, GetActorLocation().Y);
	}
	if (Movement->IsTouchingWall())
	{
		// Turn around at walls, like the walking enemies.
		Direction = -Direction;
		LOG(LogRunner, Display, "%s turns at %.1f,%.1f", GetName().c_str(), GetActorLocation().X, GetActorLocation().Y);
	}
	bWasOnGround = bOnGround;
}

FVector2D ATestRunner::GetDebugVelocity() const { return Movement->Velocity; }
void ATestRunner::SetDebugVelocity(const FVector2D& Velocity) { Movement->Velocity = Velocity; }

void ATestRunner::Render() const
{
	LPTEXTURE Texture = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	if (Texture == nullptr) return;
	float CamX, CamY;
	FRenderer::Get().GetCamPos(CamX, CamY);
	FVector2D Location = Box->GetWorldLocation();
	RECT Rect = { 0, 0, (LONG)Box->BoxSize.X, (LONG)Box->BoxSize.Y };
	FRenderer::Get().Draw(Location.X - CamX, Location.Y - CamY, Texture, &Rect, 0.85f);
}
