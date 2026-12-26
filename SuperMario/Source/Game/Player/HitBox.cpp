#include "HitBox.h"

#include "BoxComponent.h"
#include "ItemFactory.h"
#include "LegacyDraw.h"
#include "RoleLookup.h"
#include "World.h"

AHitBox::AHitBox()
{
	RenderLayer = ERenderLayer::Player;
	Box->BoxSize = FVector2D(12.0f, 8.0f);
	Box->bLegacyIntegerHalf = false;	// legacy float size
	SetEnabled(false);
}

void AHitBox::SetEnabled(bool bInEnabled)
{
	bEnabled = bInEnabled;
	Box->bCollisionEnabled = bInEnabled;	// a disabled legacy object was no collision target
}

void AHitBox::Launch(const FVector2D& Location, int InDirection, const FVector2D& InVelocity)
{
	SetActorLocation(Location);
	Direction = InDirection;
	Velocity() = InVelocity;
	SetEnabled(true);
}

void AHitBox::Tick(float DeltaMs)
{
	if (!bEnabled) return;
	MoveAndCollide(DeltaMs);
}

void AHitBox::OnCollisionHit(const FHitResult& Hit)
{
	if (IDamageable* Damageable = FindRole<IDamageable>(Hit.Other))
	{
		FDamageEvent Damage;
		Damage.Type = EDamageType::Tail;
		Damage.CauserState = -1;	// a hit box has no state
		FVector2D Location = GetActorLocation();
		Damage.CauserX = Location.X;
		Damage.CauserY = Location.Y;
		Damage.CauserDirection = Direction;
		Damage.NormalX = Hit.NormalX;
		Damage.NormalY = Hit.NormalY;
		Damageable->TakeDamage(Damage);
	}
	SetEnabled(false);
}

void AHitBox::Render() const
{
	if (!bEnabled) return;
	DrawLegacyBoundingBox(GetActorLocation(), Box->GetCollisionBox());
}

FActorHandle SpawnHitBox(float X, float Y)
{
	UWorld* World = FItemFactory::GetPlayWorld();
	if (World == nullptr) return FActorHandle();
	return World->SpawnActor<AHitBox>(FVector2D(X, Y))->GetHandle();
}
