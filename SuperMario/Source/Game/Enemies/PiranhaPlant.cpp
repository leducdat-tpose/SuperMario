#include "PiranhaPlant.h"

#include "Animations.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "GameClock.h"
#include "ItemFactory.h"
#include "Koopas.h"
#include "LegacyDraw.h"
#include "Mario.h"
#include "ObjectPool.h"
#include "PlayScene.h"

APiranhaPlant::APiranhaPlant()
{
	RenderLayer = ERenderLayer::Enemies;
	Box->BoxSize = FVector2D(PIRANHAPLANT_BBOX_WIDTH, PIRANHAPLANT_BBOX_HEIGHT);
	Accel = FVector2D(0.0f, -PIRANHAPLANT_GRAVITY);
}

void APiranhaPlant::Init(int InType)
{
	Type = InType;
	InitY = GetActorLocation().Y;
	if (Type == PIRANHAPLANT_TYPE_SHOOT) SetState(PIRANHAPLANT_STATE_HEAD_DOWN);
}

void APiranhaPlant::Tick(float DeltaMs)
{
	// TODO(movement): velocity is assigned from acceleration * dt (fixed step only).
	Velocity().Y = Accel.Y * DeltaMs;
	FVector2D Location = GetActorLocation();
	Location.Y += Velocity().Y * DeltaMs;
	SetActorLocation(Location);
	CalPosPlayer();
	GoUpAndDown();
	MoveAndCollide(DeltaMs);
}

void APiranhaPlant::GoUpAndDown()
{
	float Y = GetActorLocation().Y;
	if (bHibernate == false && (InitY - Y > PIRANHAPLANT_BBOX_HEIGHT - 4))
	{
		Accel.Y = 0;
		if (ShootStartMs == (unsigned long long)-1) ShootStartMs = FGameClock::NowMs();
		if (FGameClock::NowMs() - ShootStartMs > PIRANHAPLANT_SHOOT_DELAY_TIME)
		{
			ShootStartMs = (unsigned long long)-1;
			if (Type == PIRANHAPLANT_TYPE_SHOOT) { COVERAGE("PiranhaPlant.Shoot"); Shoot(); }
			else COVERAGE("PiranhaPlant.NoShoot");
			SetState(PIRANHAPLANT_STATE_DOWN);
		}
	}
	if (bHibernate == true && (Y - InitY > PIRANHAPLANT_BBOX_HEIGHT / 2 - 2))
	{
		Accel.Y = 0;
		if (ShootStartMs == (unsigned long long)-1) ShootStartMs = FGameClock::NowMs();
		if (FGameClock::NowMs() - ShootStartMs > PIRANHAPLANT_SHOOT_DELAY_TIME)
		{
			ShootStartMs = (unsigned long long)-1;
			SetState(PIRANHAPLANT_STATE_UP);
		}
	}
}

void APiranhaPlant::CalPosPlayer()
{
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	LPGAMEOBJECT Player = Scene != nullptr ? Scene->GetPlayer() : nullptr;
	if (Player == nullptr) return;
	float PlayerX = 0, PlayerY = 0;
	Player->GetPosition(PlayerX, PlayerY);
	FVector2D Location = GetActorLocation();
	DisXToPlayer = PlayerX - Location.X;	// may be negative
	DisYToPlayer = PlayerY - Location.Y;

	if (DisYToPlayer > 0) SetState(PIRANHAPLANT_STATE_HEAD_DOWN);
	else SetState(PIRANHAPLANT_STATE_HEAD_UP);
	if (DisXToPlayer > 0) bFlip = 1;
	else bFlip = 0;
}

void APiranhaPlant::Shoot()
{
	FVector2D Location = GetActorLocation();
	FItemFactory::SpawnFireBall(Location.X, Location.Y - 8, DisXToPlayer, DisYToPlayer);
}

void APiranhaPlant::OnCollisionHit(const FHitResult& Hit)
{
	COVERAGE("PiranhaPlant.Hit");
}

void APiranhaPlant::Render() const
{
	int AniId = ID_ANI_PIRANHAPLANT_NOT_SHOOT;
	if (Type == PIRANHAPLANT_TYPE_SHOOT)
	{
		bool bHeadUp = State == PIRANHAPLANT_STATE_HEAD_UP || State == PIRANHAPLANT_STATE_UP || State == PIRANHAPLANT_STATE_DOWN;
		bool bHeadDown = State == PIRANHAPLANT_STATE_HEAD_DOWN;
		if (bFlip)
		{
			if (bHeadUp) AniId = ID_ANI_PIRANHAPLANT_HEAD_UP_FLIP;
			else if (bHeadDown) AniId = ID_ANI_PIRANHAPLANT_HEAD_DOWN_FLIP;
		}
		else
		{
			if (bHeadUp) AniId = ID_ANI_PIRANHAPLANT_HEAD_UP;
			else if (bHeadDown) AniId = ID_ANI_PIRANHAPLANT_HEAD_DOWN;
		}
	}
	FVector2D Location = GetActorLocation();
	CAnimations::GetInstance()->Get(AniId)->Render(Location.X, Location.Y);
	DrawLegacyBoundingBox(Location, Box->GetCollisionBox());
}

void APiranhaPlant::SetState(int InState)
{
	State = InState;
	switch (State)
	{
	case PIRANHAPLANT_STATE_UP:
		Accel.Y = -PIRANHAPLANT_GRAVITY;
		bHibernate = false;
		break;
	case PIRANHAPLANT_STATE_DOWN:
		Accel.Y = PIRANHAPLANT_GRAVITY;
		bHibernate = true;
		break;
	}
}

// Moved from CHitBox::OnCollisionWithPiranhaPlant (tail) and CKoopas::OnCollisionWithPiranhaPlant
// (shell, only while sliding), by way of CPiranhaPlant.
void APiranhaPlant::TakeDamage(const FDamageEvent& Damage)
{
	if (Damage.Type == EDamageType::Tail) COVERAGE("HitBox.PiranhaPlant");
	else
	{
		COVERAGE("Koopas.PiranhaPlant");
		if (Damage.Causer->GetState() != KOOPAS_STATE_HIDE_MOVING) return;
		if (bHibernate) COVERAGE("Koopas.PiranhaPlant.Sinking");
	}
	FVector2D Location = GetActorLocation();
	Destroy();
	CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
	CObjectPool::getInstance()->getEffect()->SetValue(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
}

// Moved from CMario::OnCollisionWithPiranhaPlant, by way of CPiranhaPlant.
void APiranhaPlant::OnTouchedPlayer(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.PiranhaPlant");
	Player->DamagedMario();
}
