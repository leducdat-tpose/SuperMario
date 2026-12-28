#include "PlayerFlightComponent.h"

#include "PlayerCharacter.h"

void UPlayerFlightComponent::AllowIfReady()
{
	if (FGameClock::NowMs() - AllowFlyStartMs > MARIO_ALLOW_FLY_TIME)
	{
		AllowFlyStartMs = (ULONGLONG)-1;
		bAllowFly = true;
	}
}

void UPlayerFlightComponent::Start()
{
	bFly = true;
	bAniFly = true;
	FlyCooldownStartMs = FGameClock::NowMs();
}

bool UPlayerFlightComponent::Update()
{
	if (!bFly) return false;
	if (FGameClock::NowMs() - AllowFlyStartMs > MARIO_ALLOW_FLY_TIME)
	{
		bAllowFly = true;
		AllowFlyStartMs = (ULONGLONG)-1;
	}
	if (!bAllowFly) return false;
	if (FGameClock::NowMs() - FlyCooldownStartMs > MARIO_FLY_COOLDOWN_TIME)
	{
		bFly = false;
		FlyCooldownStartMs = (ULONGLONG)-1;
		return true;
	}
	return false;
}

void UPlayerFlightComponent::Land()
{
	bAniFly = false;
	bFly = false;
	bAllowFly = false;
	FlyCooldownStartMs = (ULONGLONG)-1;
	AllowFlyStartMs = (ULONGLONG)-1;
}
