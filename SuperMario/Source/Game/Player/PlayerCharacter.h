#pragma once

#include "Pawn.h"
#include "EngineTypes.h"
#include "GameClock.h"
#include "GameplayInterfaces.h"
#include "PlayerTypes.h"

class AHitBox;
class IHoldable;

#define MARIO_WALKING_SPEED		0.1f
#define MARIO_RUNNING_SPEED		0.2f

#define MARIO_ACCEL_WALK_X	0.0002f
#define MARIO_ACCEL_RUN_X	0.00025f
#define MARIO_DECEL_RUN_X	36.0f // deceleration on x

#define MARIO_JUMP_SPEED_Y		0.5f
#define MARIO_JUMP_RUN_SPEED_Y	0.6f
#define MARIO_FLY_SPEED_Y 0.4f

#define MARIO_GRAVITY			0.002f
#define MARIO_FLY_GRAVITY		0.001f


#define MARIO_STATE_DIE				-10
#define MARIO_STATE_IDLE			0
#define MARIO_STATE_WALKING_RIGHT	100
#define MARIO_STATE_WALKING_LEFT	200

#define MARIO_STATE_JUMP			300
#define MARIO_STATE_RELEASE_JUMP    301

#define MARIO_STATE_RUNNING_RIGHT	400
#define MARIO_STATE_RUNNING_LEFT	500

#define MARIO_STATE_SIT				600
#define MARIO_STATE_SIT_RELEASE		601

#define MARIO_STATE_ATTACK			700

#define MARIO_STATE_KICK			800

#define MARIO_STATE_FLY				900

#define MARIO_ATTACK_TIME			600
#define MARIO_KICK_ANIMATION_TIME	300
#define MARIO_TRANSFORM_RACCOON_TIME 350
#define MARIO_TRANSFORM_TIME		1200
#define MARIO_SWITCH_SCENE_OVERWORLD_TIME 3000

#pragma region ANIMATION_ID


// SMALL MARIO


//RACCOON MARIO


//MARIO KICK KOOPAS
//SMALL_MARIO

//BIG_MARIO

//RACCOON_MARIO


//MARIO_PICK_UP_KOOPAS
//MARIO_BIG
//MARIO_SMALL
//MARIO_RACCOON


#pragma endregion


#define MARIO_BIG_BBOX_WIDTH  14
#define MARIO_BIG_BBOX_HEIGHT 24
#define MARIO_BIG_SITTING_BBOX_WIDTH  14
#define MARIO_BIG_SITTING_BBOX_HEIGHT 16

#define MARIO_SIT_HEIGHT_ADJUST ((MARIO_BIG_BBOX_HEIGHT-MARIO_BIG_SITTING_BBOX_HEIGHT)/2)

#define MARIO_SMALL_BBOX_WIDTH  13
#define MARIO_SMALL_BBOX_HEIGHT 12


#define MARIO_UNTOUCHABLE_TIME 2500
#define MARIO_FLY_COOLDOWN_TIME 800 //Difference with allow fly time, use to make player has to spam Jump button to continue fly
#define MARIO_ALLOW_FLY_TIME 100 //Time to allow Mario can get in his fly form

/*
	APlayerCharacter - the player (moved from the legacy CMario, same behaviour and state-log values).

	Like the other movers, the location is the actor's, the velocity the box's (UBoxComponent::Velocity)
	and the acceleration Accel (legacy ax, ay), so the box, the proxies legacy objects collide with,
	the state log and test setup always see the current values.

	- The box follows the form (UpdateBoxSize: big, big sitting, small) with the legacy integer half
	  sizes. It blocks while alive and not untouchable (BlockingQuery, decided live) and is no
	  collision target during the power-up transform.
	- Tick is the legacy Update in the same order; the player controller (APlatformerPlayerController) calls SetState and the
	  other input functions before it, as before.
	- Collision targets are the actor boxes by order key (UWorld::GatherColliders); the hit handler
	  is the legacy OnCollisionWith with the roles found by FindRole (triggers first, then the
	  blocking response, then one player-facing role).
*/
class APlayerCharacter : public ACharacter, public IPlayer
{
public:
	APlayerCharacter();
	// Right after spawning (the legacy constructor): the intro and title scenes have no gravity.
	void Init(bool bInIntroScene);

	void Tick(float DeltaMs) override;
	void Render() const override;
	int GetDebugState() const override { return State; }

	// ICollisionSource: no scan while dead or transforming (legacy IsCollidable / IsCollisionEnabled).
	bool CanScan() const override { return State != MARIO_STATE_DIE && !bInTransform; }
	// The legacy OnCollisionWith.
	void OnCollisionHit(const FHitResult& Hit) override;

	void SetState(int InState);
	int GetState() const { return State; }
	void SetLevel(int InLevel) override;
	int GetLevel() const override { return Level; }
	// The tail form: it swings its tail (Run) and flies.
	bool HasTail() const;

	void StartUntouchable() { Untouchable = 1; UntouchableStartMs = FGameClock::NowMs(); }
	void SetAttack(bool bInAttack) { bAttack = bInAttack; }
	void SetFly(bool bInFly) { bFly = bInFly; }
	void StartFly();
	void StartAttack();
	void SetAttackDone(bool bInAttackDone) { bAttackDone = bInAttackDone; }
	void SetInIntroScene(bool bInIntro)
	{
		bInIntroScene = bInIntro;
		if (bInIntroScene) Accel.Y = 0;
	}
	void StartAllowFly() { AllowFlyStartMs = FGameClock::NowMs(); }
	void ReleaseKoopas();
	// The carried shell, or nullptr (none, or it is gone).
	IHoldable* GetHeldKoopas() const;

	// IPlayer
	void DamagedMario() override;
	void CollectCoin() override;
	void Deflect(float Vy) override { Velocity().Y = Vy; }
	void FinishLevel() override { bFinishScene = true; AutoMoving = 1; }
	int GetFacing() const override { return Nx; }
	bool IsRunKeyHeld() const override { return bKeyRunDown; }
	void HoldShell(FActorHandle Shell) override { HeldKoopas = Shell; }
	bool IsSitting() const override { return bSitting; }
	void SetInSecretRoom(bool bInSecret) override { bInSecretRoom = bInSecret; }
	bool IsInSecretRoom() const override { return bInSecretRoom; }
	void StartKick() override { SetState(MARIO_STATE_KICK); }
	void GetPlayerPosition(float& X, float& Y) const override { FVector2D L = GetActorLocation(); X = L.X; Y = L.Y; }
	void SetPlayerPosition(float X, float Y) override { SetActorLocation(FVector2D(X, Y)); }
	bool HasFinishedLevel() const override { return bFinishScene; }

	bool IsOnPlatform() const { return bOnPlatform; }
	bool IsFlying() const { return bFly; }
	bool IsFlyAllowed() const { return bAllowFly; }
	bool IsAttackDone() const { return bAttackDone; }
	// Horizontal speed (for the HUD power meter).
	float GetSpeedX() const { return Velocity().X; }

	bool bKeyRunDown = false;
	bool bKeyJumpDown = false;

private:
	static bool IsRunningSpeed(float Speed) { return fabsf(Speed) >= MARIO_RUNNING_SPEED - 0.0001f; }

	float X() const { return GetActorLocation().X; }
	float Y() const { return GetActorLocation().Y; }
	void MoveBy(float Dx, float Dy) { FVector2D L = GetActorLocation(); L.X += Dx; L.Y += Dy; SetActorLocation(L); }

	AHitBox* GetHitBox() const;
	void AddHitBox();
	void UpdateBoxSize();
	void MarioDecelerate();
	void CheckingNextToWall();
	void HoldKoopas();
	void StopKick();
	void CancelKickWhenBraking();
	void AllowToFly();
	void Fly();
	void StartTransform();

	int State = -1;
	int Nx = 1;
	FActorHandle HitBox;	// the current tail swing (an AHitBox)
	FActorHandle HeldKoopas;	// the carried shell (an AKoopas)
	bool bFinishScene = false;
	bool bInSecretRoom = false;
	bool bSitting = false;
	bool bAttack = false;		// only in the tail form
	bool bAttackDone = false;	// one swing per press of the run button
	bool bKick = false;
	bool bFly = false;
	bool bAllowFly = false;
	bool bInTransform = false;
	int TransformSmallToBig = 0;	// 1: small to big, -1: big to small, 0: other (tail)
	bool bAniFly = false;		// the flying animation
	float MaxVx = 0.0f;
	float PreX = 0;				// x when it hit a wall (stops the walking animation)
	int AutoMoving = 0;
	int Level = MARIO_LEVEL_SMALL;
	const class UPowerForm* Form = nullptr;	// UPowerForm::ForLevel(Level)
	int Untouchable = 0;
	ULONGLONG UntouchableStartMs = (ULONGLONG)-1;
	ULONGLONG AttackStartMs = (ULONGLONG)-1;
	ULONGLONG KickStartMs = (ULONGLONG)-1;
	ULONGLONG AllowFlyStartMs = (ULONGLONG)-1;
	ULONGLONG FlyCooldownStartMs = 0;
	ULONGLONG TransformStartMs = (ULONGLONG)-1;
	ULONGLONG SwitchSceneStartMs = (ULONGLONG)-1;
	bool bOnPlatform = false;
	bool bNextToWall = false;
	int Coin = 0;
	bool bInIntroScene = false;

	// What it looks like (Content/Flipbooks/Mario).
	class UFlipbookComponent* Sprite = nullptr;
};
