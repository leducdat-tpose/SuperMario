#pragma once

#include <type_traits>

#include "BoxComponent.h"
#include "GameplayInterfaces.h"

// The gameplay role TRole of a collision target (the box's owner implementing the role interface),
// or nullptr.
template <typename TRole>
TRole* FindRole(const ICollider* Target)
{
	if (const UBoxComponent* Box = dynamic_cast<const UBoxComponent*>(Target))
		return dynamic_cast<TRole*>(Box->GetOwner());
	return nullptr;
}

// The actor a collision target belongs to, or nullptr.
inline AActor* GetTargetOwner(const ICollider* Target)
{
	const UBoxComponent* Box = dynamic_cast<const UBoxComponent*>(Target);
	return Box != nullptr ? Box->GetOwner() : nullptr;
}

// Whether a collision target is a box of an actor of class TActor (e.g. "ignore other goombas").
template <typename TActor>
bool IsBoxOf(const ICollider* Target)
{
	const UBoxComponent* Box = dynamic_cast<const UBoxComponent*>(Target);
	return Box != nullptr && dynamic_cast<TActor*>(Box->GetOwner()) != nullptr;
}
