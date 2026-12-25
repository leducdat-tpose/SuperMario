#include "PlatformerMovementComponent.h"

#include <cmath>

#include "Actor.h"
#include "BoxComponent.h"
#include "World.h"
#include "Log.h"

UPlatformerMovementComponent::UPlatformerMovementComponent()
{
	bCanEverTick = true;
	TickGroup = ETickGroup::DuringPhysics;
}

void UPlatformerMovementComponent::BeginPlay()
{
	if (UpdatedBox == nullptr && GetOwner() != nullptr) UpdatedBox = GetOwner()->FindComponent<UBoxComponent>();
	CheckBoxAttachment();
}

bool UPlatformerMovementComponent::CheckBoxAttachment()
{
	if (UpdatedBox == nullptr) return false;
	// Moving the owner's root by the box's displacement is only right while the box is attached
	// (directly or through other components) to the owner's own root.
	const USceneComponent* Node = UpdatedBox;
	while (Node != nullptr && Node != GetOwner()->GetRootComponent())
	{
		if (Node->GetOwner() != GetOwner())
		{
			LOG(LogMovement, Error, "%s: the updated box is attached to another actor; movement disabled", GetOwner()->GetName().c_str());
			UpdatedBox = nullptr;
			return false;
		}
		Node = Node->GetAttachParent();
	}
	return true;
}

void UPlatformerMovementComponent::EndPlay(EEndPlayReason Reason)
{
	// The box does not move any more: others must not see a stale velocity.
	if (UpdatedBox != nullptr) UpdatedBox->SetKinematicVelocity(FVector2D());
}

void UPlatformerMovementComponent::SetMoveInput(float Direction, float Speed, float InAcceleration)
{
	if (Direction == 0.0f)
	{
		bHasInput = false;	// keep Acceleration and MaxSpeed, like the legacy idle state
		return;
	}
	bHasInput = true;
	float Sign = Direction > 0.0f ? 1.0f : -1.0f;
	Acceleration = InAcceleration * Sign;
	MaxSpeed = Speed * Sign;
}

bool UPlatformerMovementComponent::Jump()
{
	if (!bOnGround) return false;
	Velocity.Y = -JumpSpeed;
	return true;
}

void UPlatformerMovementComponent::TickComponent(float DeltaMs)
{
	if (UpdatedBox == nullptr || GetOwner() == nullptr) return;
	if (!CheckBoxAttachment()) return;	// AttachTo may have changed it since BeginPlay
	UWorld* World = GetOwner()->GetWorld();
	if (World == nullptr) return;

	// Same order as CMario::Update.
	Velocity.Y += Gravity * DeltaMs;
	Velocity.X += Acceleration * DeltaMs;
	if (!bHasInput && Velocity.X != 0.0f)
	{
		// CMario::MarioDecelerate: per step, not scaled by dt; stops (and drops the acceleration) at 0.
		float Step = std::fabs(Acceleration) * DecelerationFactor;
		if (Velocity.X > 0.0f)
		{
			Velocity.X -= Step;
			if (Velocity.X < 0.0f) { Velocity.X = 0.0f; Acceleration = 0.0f; }
		}
		else
		{
			Velocity.X += Step;
			if (Velocity.X > 0.0f) { Velocity.X = 0.0f; Acceleration = 0.0f; }
		}
	}
	if (std::fabs(Velocity.X) > std::fabs(MaxSpeed)) Velocity.X = MaxSpeed;
	bOnGround = false;
	bTouchingWall = false;

	UpdatedBox->Velocity = Velocity;
	std::vector<ICollider*> Targets;
	World->GatherColliders(Targets);
	FCollisionSystem::Process(*this, DeltaMs, Targets);
	UpdatedBox->Velocity = Velocity;
}

FBox2D UPlatformerMovementComponent::GetCollisionBox() const { return UpdatedBox->GetCollisionBox(); }
FVector2D UPlatformerMovementComponent::GetCollisionPosition() const { return UpdatedBox->GetWorldLocation(); }

void UPlatformerMovementComponent::SetCollisionPosition(const FVector2D& Position)
{
	// Move the whole actor so that the box ends up at Position (the box is attached to the root).
	USceneComponent* Root = GetOwner()->GetRootComponent();
	Root->SetWorldLocation(Root->GetWorldLocation() + (Position - UpdatedBox->GetWorldLocation()));
}

const ICollider* UPlatformerMovementComponent::GetSelfCollider() const { return UpdatedBox; }

void UPlatformerMovementComponent::OnNoCollision(float DeltaMs)
{
	SetCollisionPosition(UpdatedBox->GetWorldLocation() + Velocity * DeltaMs);
}

void UPlatformerMovementComponent::OnCollisionHit(const FHitResult& Hit)
{
	if (Hit.bBlocking && Hit.Other->IsBlockingCollider())
	{
		if (Hit.NormalY != 0)
		{
			Velocity.Y = 0.0f;
			if (Hit.NormalY < 0) bOnGround = true;
		}
		if (Hit.NormalX != 0)
		{
			Velocity.X = 0.0f;
			bTouchingWall = true;
		}
	}
	UpdatedBox->OnComponentHit.Broadcast(Hit);
}
