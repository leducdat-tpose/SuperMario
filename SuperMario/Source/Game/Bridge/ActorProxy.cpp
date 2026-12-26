#include "ActorProxy.h"

#include "Actor.h"
#include "BoxComponent.h"
#include "World.h"

CActorProxy::CActorProxy(UWorld* InWorld, AActor* InActor, UBoxComponent* InBox)
	: CGameObject(ENoDebugId::Tag), World(InWorld), Handle(InActor->GetHandle()), Box(InBox), ActorOrderKey(InActor->GetOrderKey()), ActorDebugId(InActor->GetDebugId())
{
	Refresh();
}

AActor* CActorProxy::GetActor() const { return World->Resolve(Handle); }
UBoxComponent* CActorProxy::GetBox() const { return GetActor() != nullptr ? Box : nullptr; }

void CActorProxy::Refresh()
{
	UBoxComponent* LiveBox = GetBox();
	if (LiveBox == nullptr) return;
	FVector2D Location = LiveBox->GetWorldLocation();
	x = Location.X;
	y = Location.Y;
	vx = LiveBox->Velocity.X;
	vy = LiveBox->Velocity.Y;
	FBox2D Bounds = LiveBox->GetCollisionBox();
	BoxL = Bounds.Min.X; BoxT = Bounds.Min.Y; BoxR = Bounds.Max.X; BoxB = Bounds.Max.Y;
}

void CActorProxy::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	Refresh();
	l = BoxL; t = BoxT; r = BoxR; b = BoxB;
}

int CActorProxy::IsBlocking()
{
	UBoxComponent* LiveBox = GetBox();
	return LiveBox != nullptr && LiveBox->IsBlockingCollider() ? 1 : 0;
}

int CActorProxy::IsDirectionColliable(float NormalX, float NormalY)
{
	UBoxComponent* LiveBox = GetBox();
	return LiveBox == nullptr || LiveBox->AcceptsHit(NormalX, NormalY) ? 1 : 0;
}

bool CActorProxy::IsCollisionEnabled()
{
	UBoxComponent* LiveBox = GetBox();
	return LiveBox != nullptr && LiveBox->IsColliderActive();
}

// Resolve fails for a pending-kill or freed actor: both are deleted to the legacy code.
bool CActorProxy::IsDeleted() const { return GetActor() == nullptr; }

void CActorProxy::GetSpeed(float& Vx, float& Vy) const
{
	UBoxComponent* LiveBox = GetBox();
	Vx = LiveBox != nullptr ? LiveBox->Velocity.X : vx;
	Vy = LiveBox != nullptr ? LiveBox->Velocity.Y : vy;
}

int CActorProxy::GetState() const
{
	AActor* Actor = GetActor();
	return Actor != nullptr ? Actor->GetDebugState() : state;
}

void CActorProxy::GetPosition(float& X, float& Y) const
{
	UBoxComponent* LiveBox = GetBox();
	FVector2D Location = LiveBox != nullptr ? LiveBox->GetWorldLocation() : FVector2D(x, y);
	X = Location.X;
	Y = Location.Y;
}

float CActorProxy::GetPositionX() const { float X, Y; GetPosition(X, Y); return X; }
float CActorProxy::GetPositionY() const { float X, Y; GetPosition(X, Y); return Y; }

IStompable* CActorProxy::AsStompable() { return RoleOfActor<IStompable>(); }
IPressable* CActorProxy::AsPressable() { return RoleOfActor<IPressable>(); }
IPickup* CActorProxy::AsPickup() { return RoleOfActor<IPickup>(); }
IBumpable* CActorProxy::AsBumpable() { return RoleOfActor<IBumpable>(); }
IHarmful* CActorProxy::AsHarmful() { return RoleOfActor<IHarmful>(); }
ITrigger* CActorProxy::AsTrigger() { return RoleOfActor<ITrigger>(); }
IDamageable* CActorProxy::AsDamageable() { return RoleOfActor<IDamageable>(); }
IHoldable* CActorProxy::AsHoldable() { return RoleOfActor<IHoldable>(); }
