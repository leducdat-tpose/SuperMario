#include "GameplayStatics.h"

#include "RoleLookup.h"

bool UGameplayStatics::ApplyDamage(const ICollider* Target, const FDamageEvent& Damage)
{
	IDamageable* Damageable = FindRole<IDamageable>(Target);
	if (Damageable == nullptr) return false;
	Damageable->TakeDamage(Damage);
	return true;
}
