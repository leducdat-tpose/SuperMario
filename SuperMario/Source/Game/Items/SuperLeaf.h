#pragma once

#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define SUPERLEAF_GRAVITY 0.001f
#define SUPERLEAF_SPEED 0.04f
#define SUPERLEAF_TIME_TURN_STATE 500
#define SUPERLEAF_BBOX_WIDTH 16
#define SUPERLEAF_BBOX_HEIGHT 16
#define SUPERLEAF_STATE_FALL_LEFT 100
#define SUPERLEAF_STATE_FALL_RIGHT 200

/*
	ASuperLeaf - the super leaf (moved from the legacy CSuperLeaf, same behaviour and state-log
	values). Falls slowly, swinging left and right every SUPERLEAF_TIME_TURN_STATE ms. IPickup: big
	becomes the tail form, 1000 points.

	Known legacy bug, kept on purpose (behaviour-preserving move): when the leaf lands on something
	blocking it stops scanning for collisions (the legacy inverted isCollidable flag), and as its
	vertical velocity is assigned again every step it then sinks slowly through the floor.
*/
class ASuperLeaf : public ABoxMoverActor, public IPickup
{
public:
	ASuperLeaf();
	// Right after spawning (the legacy constructor).
	void Init();

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	void SetState(int InState);

	// IPickup
	void OnPickedUp(IPlayer* Player, const FHitInfo& Hit) override;
	// The legacy OnCollisionWith.
	void OnCollisionHit(const FHitResult& Hit) override;

private:
	int State = -1;
	unsigned long long FallStartMs = (unsigned long long)-1;

	// What it looks like (Content/Flipbooks/SuperLeaf).
	class UFlipbookComponent* Sprite = nullptr;
};
