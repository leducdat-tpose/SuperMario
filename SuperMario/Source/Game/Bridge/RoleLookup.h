#pragma once

#include <type_traits>

#include "BoxComponent.h"
#include "GameObject.h"
#include "GameplayInterfaces.h"
#include "LegacyCollision.h"

/*
	Gameplay roles of a collision target, whatever it is: a legacy object answers through its
	As...() queries, an actor's box through its owner implementing the role interface. Actors use it
	in their hit handlers so they treat legacy and migrated targets alike.
*/
namespace RoleLookup
{
	template <typename TRole> TRole* LegacyRole(CGameObject* Object);
	template <> inline IStompable* LegacyRole<IStompable>(CGameObject* Object) { return Object->AsStompable(); }
	template <> inline IPressable* LegacyRole<IPressable>(CGameObject* Object) { return Object->AsPressable(); }
	template <> inline IPickup* LegacyRole<IPickup>(CGameObject* Object) { return Object->AsPickup(); }
	template <> inline IBumpable* LegacyRole<IBumpable>(CGameObject* Object) { return Object->AsBumpable(); }
	template <> inline IHarmful* LegacyRole<IHarmful>(CGameObject* Object) { return Object->AsHarmful(); }
	template <> inline ITrigger* LegacyRole<ITrigger>(CGameObject* Object) { return Object->AsTrigger(); }
	template <> inline IDamageable* LegacyRole<IDamageable>(CGameObject* Object) { return Object->AsDamageable(); }
	template <> inline IHoldable* LegacyRole<IHoldable>(CGameObject* Object) { return Object->AsHoldable(); }
}

// The role TRole of a collision target, or nullptr.
template <typename TRole>
TRole* FindRole(const ICollider* Target)
{
	if (const FLegacyCollider* Legacy = dynamic_cast<const FLegacyCollider*>(Target))
		return RoleLookup::LegacyRole<TRole>(Legacy->GetLegacyObject());
	if (const UBoxComponent* Box = dynamic_cast<const UBoxComponent*>(Target))
		return dynamic_cast<TRole*>(Box->GetOwner());
	return nullptr;
}

// Whether a collision target is a box of an actor of class TActor (e.g. "ignore other goombas").
template <typename TActor>
bool IsBoxOf(const ICollider* Target)
{
	const UBoxComponent* Box = dynamic_cast<const UBoxComponent*>(Target);
	return Box != nullptr && dynamic_cast<TActor*>(Box->GetOwner()) != nullptr;
}
