#include "CheckFall.h"

#include "BoxComponent.h"
#include "Coverage.h"
#include "ItemFactory.h"
#include "LegacyDraw.h"
#include "World.h"

ACheckFall::ACheckFall()
{
	RenderLayer = ERenderLayer::Enemies;
	Accel = FVector2D(0.0f, CHECKFALL_GRAVITY);
	Box->bLegacyIntegerHalf = false;
	Box->bCollisionEnabled = false;
}

void ACheckFall::Init(float Width, float Height)
{
	Box->BoxSize = FVector2D(Width, Height);
	SetEnabled(false);
}

void ACheckFall::SetEnabled(bool bInEnabled)
{
	bEnabled = bInEnabled;
	Box->bCollisionEnabled = bInEnabled;	// a disabled legacy object was no collision target
}

void ACheckFall::SetX(float X) { FVector2D L = GetActorLocation(); L.X = X; SetActorLocation(L); }
void ACheckFall::SetY(float Y) { FVector2D L = GetActorLocation(); L.Y = Y; SetActorLocation(L); }

void ACheckFall::Tick(float DeltaMs)
{
	if (!bEnabled) return;
	Velocity().Y += Accel.Y * DeltaMs;
	MoveAndCollide(DeltaMs);
}

void ACheckFall::OnNoCollision(float DeltaMs)
{
	FVector2D Location = GetActorLocation();
	Location.Y += Velocity().Y * DeltaMs;
	SetActorLocation(Location);
}

void ACheckFall::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("CheckFall.Hit");
}

void ACheckFall::Render() const
{
	if (!bEnabled) return;
	DrawLegacyBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

FActorHandle SpawnCheckFall(float X, float Y, float Width, float Height)
{
	UWorld* World = FItemFactory::GetPlayWorld();
	if (World == nullptr) return FActorHandle();
	ACheckFall* CheckFall = World->SpawnActor<ACheckFall>(FVector2D(X, Y));
	CheckFall->Init(Width, Height);
	return CheckFall->GetHandle();
}
