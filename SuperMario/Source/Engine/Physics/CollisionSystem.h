#pragma once

#include <vector>

#include "MathTypes.h"

/*
	FCollisionSystem - swept AABB collision, ported 1:1 from the legacy CCollision::Process so moved
	objects behave exactly as before (same sweep, same X/Y resolution order, same push factor,
	same callback order). Positions are box centres in game pixels, velocities in px/ms.

	Targets implement ICollider. Sources implement ICollisionSource: the system reads the source's
	box and velocity, calls back on hits and reads the velocity again after a callback (the legacy
	code changes velocity inside the hit callback, and the second sweep sees that change).

	UBoxComponent is the collider of the actors; tests may implement ICollider directly.
*/

class ICollider
{
public:
	virtual ~ICollider() = default;

	// Box at the start of the step.
	virtual FBox2D GetCollisionBox() const = 0;
	virtual FVector2D GetCollisionVelocity() const = 0;
	// Blocking colliders stop the source (ground, blocks); others only report a hit (coins).
	virtual bool IsBlockingCollider() const = 0;
	// Disabled, deleted or box-less colliders are skipped when scanning.
	virtual bool IsColliderActive() const = 0;
	// Deleted colliders are also skipped when choosing the blocking hit, including re-filters after a
	// callback (the legacy Filter checks only "deleted", not "disabled").
	virtual bool IsColliderDeleted() const { return !IsColliderActive(); }
	// One-way rule: may a source hit this collider with this normal? (legacy IsDirectionColliable)
	virtual bool AcceptsHit(float NormalX, float NormalY) const { return true; }
};

struct FHitResult
{
	ICollider* Other = nullptr;
	float Time = 0.0f;			// 0..1 along this step's relative movement
	float NormalX = 0.0f;		// -1/1 when hit on X (normal points out of Other towards the source)
	float NormalY = 0.0f;		// -1/1 when hit on Y (-1: source landed on top of Other)
	FVector2D Delta;			// relative movement of the source for this step
	bool bBlocking = false;
};

class ICollisionSource
{
public:
	virtual ~ICollisionSource() = default;

	virtual FBox2D GetCollisionBox() const = 0;
	virtual FVector2D GetCollisionVelocity() const = 0;
	virtual FVector2D GetCollisionPosition() const = 0;
	virtual void SetCollisionPosition(const FVector2D& Position) = 0;
	// The source itself as a collider, so it is never its own target (may be nullptr).
	virtual const ICollider* GetSelfCollider() const { return nullptr; }
	// Legacy gating: an inactive (disabled/deleted) source neither moves nor collides; a source that
	// cannot scan (not collidable, no box) only moves freely.
	virtual bool IsSourceActive() const { return true; }
	virtual bool CanScan() const { return true; }

	// No collision this step: move freely (legacy OnNoCollision: position += velocity * dt).
	virtual void OnNoCollision(float DeltaMs) = 0;
	// A hit (blocking ones while resolving, then the non-blocking ones, as the legacy code does).
	virtual void OnCollisionHit(const FHitResult& Hit) = 0;
};

class FCollisionSystem
{
public:
	static constexpr float BlockPushFactor = 0.4f;

	// Moves Source by its velocity for DeltaMs against Targets, resolving blocking hits.
	static void Process(ICollisionSource& Source, float DeltaMs, const std::vector<ICollider*>& Targets);

	// Whether a blocking collider that can be landed on (AcceptsHit from above) overlaps Probe,
	// edges touching not counting; Ignore is skipped. A query for movers that look ahead (a
	// walker that turns at the end of the ground).
	static bool AnyBlockingOverlap(const FBox2D& Probe, const std::vector<ICollider*>& Targets, const ICollider* Ignore = nullptr);

	// The sweep itself (moving box M by D against static box S). Time < 0 means no hit.
	static void SweptAABB(const FBox2D& Moving, const FVector2D& Delta, const FBox2D& Static,
		float& OutTime, float& OutNormalX, float& OutNormalY);

private:
	struct FEvent
	{
		FHitResult Hit;
		bool bDeleted = false;
	};

	static FEvent Sweep(const ICollisionSource& Source, float DeltaMs, ICollider* Target);
	static void Filter(std::vector<FEvent>& Events, int& OutX, int& OutY, bool bFilterX, bool bFilterY);
};
