#pragma once

#include "AssetIDs.h"
#include "BoxMoverActor.h"
#include "GameplayInterfaces.h"

#define LUCKYBOX_DEFLECT_GRAVITY 0.0005f
#define LUCKYBOX_DEFLECT_SPEED 0.07f
#define LUCKYBOX_WIDTH 16
#define LUCKYBOX_BBOX_WIDTH 16
#define LUCKYBOX_BBOX_HEIGHT 16
#define LUCKYBOX_STATE_NORMAL 100
#define LUCKYBOX_STATE_DEFLECT 200
#define LUCKYBOX_MOVING_Y 5.0f
#define TIME_TO_UP_DOWN 500

/*
	ALuckyBox - the question block (moved from the legacy CLuckyBox, same behaviour and state-log
	values). Blocking. Hit from below by the player (IBumpable) or by a sliding shell (IDamageable) it
	bounces and, the first time, gives its item: a coin, or a power-up chosen by the player's form.
	It moves only while bouncing (vertically, without scanning: legacy IsCollidable 0).
*/
class ALuckyBox : public ABoxMoverActor, public IBumpable, public IDamageable
{
public:
	ALuckyBox();
	// Right after spawning (the legacy constructor).
	void Init(int InObjectSpawned);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	void SetState(int InState);
	void Bump();
	bool IsCollected() const { return bCollected; }

	// IBumpable
	void OnBumpedByPlayer(IPlayer* Player, const FHitInfo& Hit) override;
	// IDamageable
	void TakeDamage(const FDamageEvent& Damage) override;
	// The legacy OnCollisionWith (empty; never called: it does not scan) and OnNoCollision (vertical).
	void OnCollisionHit(const FHitResult& Hit) override {}
	void OnNoCollision(float DeltaMs) override;

private:
	void SpawnObject();

	int State = -1;
	float InitY = 0;
	unsigned long long FallStartMs = (unsigned long long)-1;
	bool bCollected = false;
	int ObjectSpawned = OBJECT_TYPE_COIN;

	// What it looks like (Content/Flipbooks/LuckyBox).
	class UFlipbookComponent* Sprite = nullptr;
};
