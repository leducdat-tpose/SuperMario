#include "BoxMoverActor.h"

#include "BoxComponent.h"
#include "World.h"

ABoxMoverActor::ABoxMoverActor()
{
	Box = CreateComponent<UBoxComponent>("Box");
	Box->bBlocking = false;
	Box->AttachTo(GetRootComponent());
}

FVector2D& ABoxMoverActor::Velocity() { return Box->Velocity; }
const FVector2D& ABoxMoverActor::Velocity() const { return Box->Velocity; }
FVector2D ABoxMoverActor::GetDebugVelocity() const { return Box->Velocity; }
void ABoxMoverActor::SetDebugVelocity(const FVector2D& InVelocity) { Box->Velocity = InVelocity; }
FBox2D ABoxMoverActor::GetCollisionBox() const { return Box->GetCollisionBox(); }
FVector2D ABoxMoverActor::GetCollisionVelocity() const { return Box->Velocity; }
const ICollider* ABoxMoverActor::GetSelfCollider() const { return Box; }

void ABoxMoverActor::IntegrateVelocity(float DeltaMs)
{
	Box->Velocity.Y += Accel.Y * DeltaMs;
	Box->Velocity.X += Accel.X * DeltaMs;
}

void ABoxMoverActor::MoveAndCollide(float DeltaMs)
{
	std::vector<ICollider*> Targets;
	GetWorld()->GatherColliders(Targets);
	FCollisionSystem::Process(*this, DeltaMs, Targets);
}

void ABoxMoverActor::OnNoCollision(float DeltaMs)
{
	FVector2D Location = GetActorLocation();
	Location.X += Box->Velocity.X * DeltaMs;
	Location.Y += Box->Velocity.Y * DeltaMs;
	SetActorLocation(Location);
}
