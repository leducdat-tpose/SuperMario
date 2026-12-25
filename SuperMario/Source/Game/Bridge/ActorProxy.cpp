#include "ActorProxy.h"

#include "Actor.h"
#include "BoxComponent.h"

CActorProxy::CActorProxy(AActor* InActor, UBoxComponent* InBox)
	: CGameObject(ENoDebugId::Tag), Actor(InActor), Box(InBox), Handle(InActor->GetHandle())
{
	Refresh();
}

void CActorProxy::Refresh()
{
	FVector2D Location = Box->GetWorldLocation();
	x = Location.X;
	y = Location.Y;
	vx = Box->Velocity.X;
	vy = Box->Velocity.Y;
	isDeleted = Actor->IsPendingKill();
}

bool CActorProxy::IsDeleted() const { return Actor->IsPendingKill(); }

void CActorProxy::GetSpeed(float& Vx, float& Vy) const
{
	Vx = Box->Velocity.X;
	Vy = Box->Velocity.Y;
}

int CActorProxy::GetDebugIdOfActor() const { return Actor->GetDebugId(); }

void CActorProxy::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	Refresh();
	FBox2D Bounds = Box->GetCollisionBox();
	l = Bounds.Min.X; t = Bounds.Min.Y; r = Bounds.Max.X; b = Bounds.Max.Y;
}

int CActorProxy::IsBlocking() { return Box->IsBlockingCollider() ? 1 : 0; }
bool CActorProxy::IsCollisionEnabled() { return Box->IsColliderActive(); }

IStompable* CActorProxy::AsStompable() { return dynamic_cast<IStompable*>(Actor); }
IPressable* CActorProxy::AsPressable() { return dynamic_cast<IPressable*>(Actor); }
IPickup* CActorProxy::AsPickup() { return dynamic_cast<IPickup*>(Actor); }
IBumpable* CActorProxy::AsBumpable() { return dynamic_cast<IBumpable*>(Actor); }
IHarmful* CActorProxy::AsHarmful() { return dynamic_cast<IHarmful*>(Actor); }
ITrigger* CActorProxy::AsTrigger() { return dynamic_cast<ITrigger*>(Actor); }
IDamageable* CActorProxy::AsDamageable() { return dynamic_cast<IDamageable*>(Actor); }
