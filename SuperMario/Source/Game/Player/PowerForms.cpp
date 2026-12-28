#include "PowerForms.h"

#include <cmath>
#include <cstring>

#include "PlayerCharacter.h"

static bool IsRunningSpeed(float Speed) { return fabsf(Speed) >= MARIO_RUNNING_SPEED - 0.0001f; }

const UPowerForm* UPowerForm::ForLevel(int Level)
{
	static const USmallForm Small;
	static const UBigForm Big;
	static const UTailForm Tail;
	switch (Level)
	{
	case MARIO_LEVEL_SMALL: return &Small;
	case MARIO_LEVEL_BIG: return &Big;
	case MARIO_LEVEL_RACCOON: return &Tail;
	default: return nullptr;
	}
}

int USmallForm::GetLevel() const { return MARIO_LEVEL_SMALL; }
int UBigForm::GetLevel() const { return MARIO_LEVEL_BIG; }
int UTailForm::GetLevel() const { return MARIO_LEVEL_RACCOON; }
int UBigForm::GetLevelOnDamaged() const { return MARIO_LEVEL_SMALL; }
int UTailForm::GetLevelOnDamaged() const { return MARIO_LEVEL_BIG; }

// Integer half sizes, like the legacy GetBoundingBox (UBoxComponent rounds the same way).
FVector2D USmallForm::GetBoxSize(bool) const { return FVector2D(MARIO_SMALL_BBOX_WIDTH, MARIO_SMALL_BBOX_HEIGHT); }
FVector2D UBigForm::GetBoxSize(bool bSitting) const
{
	if (bSitting) return FVector2D(MARIO_BIG_SITTING_BBOX_WIDTH, MARIO_BIG_SITTING_BBOX_HEIGHT);
	return FVector2D(MARIO_BIG_BBOX_WIDTH, MARIO_BIG_BBOX_HEIGHT);
}

const char* USmallForm::SelectAnimation(const FPlayerAnimationInput& In) const
{
	float Vx = In.Vx;
	float Ax = In.Ax;
	const char* AniId = nullptr;
	if (!In.bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = In.Nx >= 0 ? "SmallJumpRunRight" : "SmallJumpRunLeft";
		else
			AniId = In.Nx >= 0 ? "SmallJumpWalkRight" : "SmallJumpWalkLeft";
	}
	else if (In.bSitting)
		AniId = In.Nx > 0 ? "SitRight" : "SitLeft";
	else if (Vx == 0 || In.bNextToWall)
		AniId = In.Nx > 0 ? "SmallIdleRight" : "SmallIdleLeft";
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "SmallBraceRight";
		else if (In.bKick) AniId = "SmallKickRight";
		else if (IsRunningSpeed(Vx)) AniId = "SmallRunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "SmallWalkingRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "SmallBraceLeft";
		else if (In.bKick) AniId = "SmallKickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "SmallRunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "SmallWalkingLeft";
	}

	if (AniId == nullptr) AniId = "SmallIdleRight";
	return AniId;
}

const char* UBigForm::SelectAnimation(const FPlayerAnimationInput& In) const
{
	float Vx = In.Vx;
	float Ax = In.Ax;
	const char* AniId = nullptr;
	if (!In.bOnPlatform)
	{
		if (IsRunningSpeed(Vx))
			AniId = In.Nx >= 0 ? "JumpRunRight" : "JumpRunLeft";
		else
			AniId = In.Nx >= 0 ? "JumpWalkRight" : "JumpWalkLeft";
	}
	else if (In.bSitting)
		AniId = In.Nx > 0 ? "SitRight" : "SitLeft";
	else if (Vx == 0 || In.bNextToWall)
		AniId = In.Nx > 0 ? "IdleRight" : "IdleLeft";
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "BraceRight";
		else if (In.bKick) AniId = "KickRight";
		else if (IsRunningSpeed(Vx)) AniId = "RunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "WalkingRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "BraceLeft";
		else if (In.bKick) AniId = "KickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "RunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "WalkingLeft";
	}

	if (AniId == nullptr) AniId = "IdleRight";
	return AniId;
}

const char* UTailForm::SelectAnimation(const FPlayerAnimationInput& In) const
{
	float Vx = In.Vx;
	float Ax = In.Ax;
	const char* AniId = nullptr;
	if (In.bAniFly)
	{
		if (IsRunningSpeed(Vx))
			AniId = In.Nx >= 0 ? "RaccoonFlyFastRight" : "RaccoonFlyFastLeft";
		else
			AniId = In.Nx >= 0 ? "RaccoonFlyRight" : "RaccoonFlyLeft";
	}
	else if (!In.bOnPlatform)
	{
		if (fabsf(Ax) == MARIO_ACCEL_RUN_X)
			AniId = In.Nx >= 0 ? "RaccoonJumpRunRight" : "RaccoonJumpRunLeft";
		else
			AniId = In.Nx >= 0 ? "RaccoonJumpWalkRight" : "RaccoonJumpWalkLeft";
	}
	else if (In.bSitting)
		AniId = In.Nx > 0 ? "RaccoonSitRight" : "RaccoonSitLeft";
	else if (Vx == 0 || In.bNextToWall)
	{
		if (In.bAttack) AniId = In.Nx > 0 ? "RaccoonAttackRight" : "RaccoonAttackLeft";
		else AniId = In.Nx > 0 ? "RaccoonIdleRight" : "RaccoonIdleLeft";
	}
	else if (Vx > 0)
	{
		if (Ax < 0) AniId = "RaccoonBraceRight";
		else if (In.bKick) AniId = "RaccoonKickRight";
		else if (IsRunningSpeed(Vx)) AniId = "RaccoonRunningRight";
		else if (Vx > 0 && Vx < MARIO_RUNNING_SPEED) AniId = "RaccoonWalkingRight";
		if (In.bAttack && AniId != nullptr && strcmp(AniId, "RaccoonWalkingRight") == 0) AniId = "RaccoonAttackRight";
	}
	else // Vx < 0
	{
		if (Ax > 0) AniId = "RaccoonBraceLeft";
		else if (In.bKick) AniId = "RaccoonKickLeft";
		else if (IsRunningSpeed(Vx)) AniId = "RaccoonRunningLeft";
		else if (-MARIO_RUNNING_SPEED < Vx && Vx < 0) AniId = "RaccoonWalkingLeft";
		if (In.bAttack && AniId != nullptr && strcmp(AniId, "RaccoonWalkingLeft") == 0) AniId = "RaccoonAttackLeft";
	}

	if (AniId == nullptr) AniId = "RaccoonIdleRight";
	return AniId;
}
