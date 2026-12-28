#pragma once

#include "MathTypes.h"
#include "Object.h"

// What the form needs to pick the player's animation (read from the player each draw).
struct FPlayerAnimationInput
{
	bool bOnPlatform = false;
	bool bSitting = false;
	bool bKick = false;
	bool bAttack = false;
	bool bAniFly = false;	// the flying animation
	bool bNextToWall = false;
	float Vx = 0;			// horizontal speed
	float Ax = 0;			// horizontal acceleration
	int Nx = 1;				// facing
};

/*
	UPowerForm - what the player's power-up level changes (strategy, one stateless instance per
	form): the box, the animations, what the form can do, and what a hit turns it into.
	USmallForm, UBigForm and UTailForm are the levels MARIO_LEVEL_SMALL / BIG / RACCOON; the level
	number stays the player's state (logs, scripts, the HUD), the form is looked up from it.
	Changing form (APlayerCharacter::SetLevel) keeps the feet in place and plays the transform.
*/
class UPowerForm : public UObject
{
public:
	// The form of a level, or nullptr for an unknown level.
	static const UPowerForm* ForLevel(int Level);

	virtual int GetLevel() const = 0;
	virtual FVector2D GetBoxSize(bool bSitting) const = 0;
	virtual const char* SelectAnimation(const FPlayerAnimationInput& In) const = 0;
	virtual bool CanSit() const { return true; }
	virtual bool CanHoldShell() const { return true; }
	// The tail: swinging it (attack) and flying.
	virtual bool HasTail() const { return false; }
	// The level a hit leaves, or 0: the player dies.
	virtual int GetLevelOnDamaged() const = 0;
	// The coverage point of taking a hit in this form (regression scripts check them).
	virtual const char* GetDamageCoverageName() const = 0;
};

class USmallForm : public UPowerForm
{
public:
	int GetLevel() const override;
	FVector2D GetBoxSize(bool bSitting) const override;
	const char* SelectAnimation(const FPlayerAnimationInput& In) const override;
	bool CanSit() const override { return false; }
	int GetLevelOnDamaged() const override { return 0; }
	const char* GetDamageCoverageName() const override { return "Mario.Damage.SmallDies"; }
};

class UBigForm : public UPowerForm
{
public:
	int GetLevel() const override;
	FVector2D GetBoxSize(bool bSitting) const override;
	const char* SelectAnimation(const FPlayerAnimationInput& In) const override;
	int GetLevelOnDamaged() const override;
	const char* GetDamageCoverageName() const override { return "Mario.Damage.BigToSmall"; }
};

class UTailForm : public UBigForm
{
public:
	int GetLevel() const override;
	const char* SelectAnimation(const FPlayerAnimationInput& In) const override;
	bool CanHoldShell() const override { return false; }
	bool HasTail() const override { return true; }
	int GetLevelOnDamaged() const override;
	const char* GetDamageCoverageName() const override { return "Mario.Damage.TailToBig"; }
};
