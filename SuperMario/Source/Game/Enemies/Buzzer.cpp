#include "Buzzer.h"

#include <cmath>

#include "AudioSystem.h"
#include "BoundingBoxDraw.h"
#include "BoxComponent.h"
#include "Coverage.h"
#include "Effects.h"
#include "FlipbookComponent.h"
#include "GameClock.h"
#include "Koopas.h"
#include "PlayerTypes.h"

ABuzzer::ABuzzer() : AEnemyBase("Buzzer")
{
	RenderLayer = ERenderLayer::Enemies;
	Box->BoxSize = FVector2D(BUZZER_BBOX_WIDTH, BUZZER_BBOX_HEIGHT);
	bCanScan = false;	// flies through the level
}

void ABuzzer::Init(float InRange, int InDirection)
{
	Origin = GetActorLocation();
	Range = InRange > 0 ? InRange : 48.0f;
	Direction = InDirection < 0 ? -1 : 1;
	State = BUZZER_STATE_FLYING;
	SpawnMs = FGameClock::NowMs();
}

// Back and forth over [Origin.X - Range, Origin.X + Range] at BUZZER_SPEED_X (a triangle wave that
// starts at the origin going Direction), and a sine wave up and down.
FVector2D ABuzzer::PathAt(float Ms) const
{
	const float Period = 4.0f * Range / BUZZER_SPEED_X;
	float Phase = fmodf(Ms, Period) / Period;	// 0..1: 0 origin, .25 one end, .75 the other
	float Tri = Phase < 0.25f ? Phase * 4.0f : Phase < 0.75f ? 2.0f - Phase * 4.0f : Phase * 4.0f - 4.0f;
	float X = Origin.X + Direction * Range * Tri;
	float Y = Origin.Y + BUZZER_WAVE_HEIGHT * sinf(Ms * 6.2831853f / BUZZER_WAVE_MS);
	return FVector2D(X, Y);
}

void ABuzzer::Tick(float DeltaMs)
{
	if (State == BUZZER_STATE_KNOCKED_OUT)
	{
		if (FGameClock::NowMs() - KnockedOutMs > BUZZER_KNOCKED_OUT_TIMEOUT) { Destroy(); return; }
		IntegrateVelocity(DeltaMs);
		MoveAndCollide(DeltaMs);	// cannot scan: moves freely
		return;
	}
	if (DeltaMs <= 0) return;
	float Ms = (float)(FGameClock::NowMs() - SpawnMs);
	FVector2D Next = PathAt(Ms + DeltaMs);
	// The velocity of this step (for the player's sweep against it and the state log).
	Velocity() = FVector2D((Next.X - GetActorLocation().X) / DeltaMs, (Next.Y - GetActorLocation().Y) / DeltaMs);
	SetActorLocation(Next);
}

void ABuzzer::Render() const
{
	FVector2D Location = GetActorLocation();
	Sprite->Play(State == BUZZER_STATE_KNOCKED_OUT ? "KnockedOut" : "Flying");
	Sprite->RenderAt(Location.X, Location.Y);
	DrawBoundingBox(Location, Box->GetCollisionBox());
}

void ABuzzer::KnockOut(float FromX)
{
	FVector2D Location = GetActorLocation();
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_POINT, 100);
	State = BUZZER_STATE_KNOCKED_OUT;
	KnockedOutMs = FGameClock::NowMs();
	Accel = FVector2D(0.0f, BUZZER_GRAVITY);
	Velocity() = FVector2D(FromX < Location.X ? 0.05f : -0.05f, -BUZZER_KNOCK_SPEED);
}

void ABuzzer::OnStomped(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Buzzer");
	if (State != BUZZER_STATE_FLYING) return;
	COVERAGE("Mario.Buzzer.Stomp");
	KnockOut(Player->GetPlayerX());	// away from the player
	Player->Deflect(-MARIO_JUMP_DEFLECT_SPEED);
	FAudioSystem::Get().Play("Stomp");
}

void ABuzzer::OnTouchedFromSide(IPlayer* Player, const FHitInfo& Hit)
{
	COVERAGE("Mario.Buzzer");
	if (State != BUZZER_STATE_FLYING) return;
	COVERAGE("Mario.Buzzer.Damage");
	Player->DamagedMario();
}

void ABuzzer::TakeDamage(const FDamageEvent& Damage)
{
	if (State != BUZZER_STATE_FLYING) return;
	if (Damage.Type == EDamageType::Shell && Damage.CauserState != KOOPAS_STATE_HIDE_MOVING) return;
	COVERAGE(Damage.Type == EDamageType::Tail ? "HitBox.Buzzer" : "Koopas.Buzzer");
	FVector2D Location = GetActorLocation();
	FEffectPool::Get().Play(Location.X, Location.Y, EFFECT_TYPE_KABOOM, 0, 0.0f, 0.0f);
	KnockOut(Damage.CauserX);
}
