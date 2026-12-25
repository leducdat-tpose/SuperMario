#include "LegacyCollision.h"

#include "GameObject.h"
#include "Collision.h"

FBox2D FLegacyCollider::GetCollisionBox() const
{
	float l, t, r, b;
	Object->GetBoundingBox(l, t, r, b);
	return FBox2D(FVector2D(l, t), FVector2D(r, b));
}

FVector2D FLegacyCollider::GetCollisionVelocity() const
{
	float vx, vy;
	Object->GetSpeed(vx, vy);
	return FVector2D(vx, vy);
}

bool FLegacyCollider::IsBlockingCollider() const { return Object->IsBlocking() != 0; }

bool FLegacyCollider::IsColliderActive() const
{
	return Object->IsEnable() && !Object->IsDeleted() && Object->IsCollisionEnabled();
}

bool FLegacyCollider::IsColliderDeleted() const { return Object->IsDeleted(); }

bool FLegacyCollider::AcceptsHit(float NormalX, float NormalY) const
{
	return Object->IsDirectionColliable(NormalX, NormalY) == 1;
}

FBox2D FLegacySource::GetCollisionBox() const
{
	float l, t, r, b;
	Object->GetBoundingBox(l, t, r, b);
	return FBox2D(FVector2D(l, t), FVector2D(r, b));
}

FVector2D FLegacySource::GetCollisionVelocity() const
{
	float vx, vy;
	Object->GetSpeed(vx, vy);
	return FVector2D(vx, vy);
}

FVector2D FLegacySource::GetCollisionPosition() const
{
	return FVector2D(Object->GetPositionX(), Object->GetPositionY());
}

void FLegacySource::SetCollisionPosition(const FVector2D& Position) { Object->SetPosition(Position.X, Position.Y); }

void FLegacySource::OnNoCollision(float DeltaMs) { Object->OnNoCollision((DWORD)DeltaMs); }

bool FLegacySource::IsSourceActive() const { return Object->IsEnable() && !Object->IsDeleted(); }
bool FLegacySource::CanScan() const { return Object->CanCollideAsSource(); }

void FLegacySource::OnCollisionHit(const FHitResult& Hit)
{
	const FLegacyCollider* Target = dynamic_cast<const FLegacyCollider*>(Hit.Other);
	if (Target == nullptr) return;
	CCollisionEvent Event(Hit.Time, Hit.NormalX, Hit.NormalY, Hit.Delta.X, Hit.Delta.Y, Target->GetLegacyObject(), Object);
	Object->OnCollisionWith(&Event);
}
