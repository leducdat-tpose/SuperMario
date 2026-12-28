#pragma once

#include "GameplayInterfaces.h"

class ICollider;

/*
	UGameplayStatics - gameplay helpers that act on whatever was hit (Unreal style).
*/
class UGameplayStatics
{
public:
	// Delivers Damage to the target if it can take damage (IDamageable). Returns whether it could.
	static bool ApplyDamage(const ICollider* Target, const FDamageEvent& Damage);
};
