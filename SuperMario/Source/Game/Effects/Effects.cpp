#include "Effects.h"
#include "AudioSystem.h"
#include "FlipbookComponent.h"

#include <cstdlib>

#include "Animations.h"
#include "PlatformerGameInstance.h"
#include "AssetIDs.h"
#include "Define.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "ItemFactory.h"
#include "Textures.h"
#include "World.h"

AEffects::AEffects()
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter("Effects");
	// Below the Effects layer on purpose: drawn by order key among the world actors, as the legacy
	// effects were drawn in list order.
	RenderLayer = ERenderLayer::Player;
}

void AEffects::Tick(float DeltaMs)
{
	if (Type == EFFECT_TYPE_NONE) return;
	if (Type == EFFECT_TYPE_SWITCH_SCENE)
	{
		AlphaSwitchScene -= 0.05f;
		if (AlphaSwitchScene <= 0)
		{
			Destroy();
			return;	// a deleted legacy object did not move any more
		}
	}
	// Velocity from acceleration * dt (legacy tuning; dt is always the fixed step).
	Velocity.Y = Ay * DeltaMs;
	if (FGameClock::NowMs() - ExistStartMs > EFFECT_EXIST_TIME && Type != EFFECT_TYPE_SWITCH_SCENE)
	{
		ExistStartMs = (ULONGLONG)-1;
		Reset();
	}
	// The legacy OnNoCollision (an effect never scanned for collisions).
	if (Type == EFFECT_TYPE_NONE) return;
	FVector2D Location = GetActorLocation();
	Location.X += Velocity.X * DeltaMs;
	Location.Y += Velocity.Y * DeltaMs;
	SetActorLocation(Location);
}

void AEffects::Render() const
{
	if (Type == EFFECT_TYPE_NONE) return;
	FVector2D Location = GetActorLocation();
	if (Type == EFFECT_TYPE_SWITCH_SCENE)
	{
		RECT Rect;
		LPTEXTURE SwitchScene = CTextures::GetInstance()->Get(ID_TEX_SWITCH_SCENE_EFFECT);
		Rect.left = 0;
		Rect.top = 0;
		Rect.right = SCREEN_WIDTH;
		Rect.bottom = SCREEN_HEIGHT;
		FRenderer::Get().Draw(Location.X, Location.Y, SwitchScene, &Rect, AlphaSwitchScene);
		return;
	}
	const char* AniId = "100Point";
	if (Type == EFFECT_TYPE_POINT)
	{
		if (Point == 200) AniId = "200Point";
		else if (Point == 400) AniId = "400Point";
		else if (Point == 800) AniId = "800Point";
		else if (Point == 1000) AniId = "1000Point";
		else if (Point == 2000) AniId = "2000Point";
		else if (Point == 4000) AniId = "4000Point";
		else if (Point == 8000) AniId = "8000Point";
	}
	else if (Type == EFFECT_TYPE_KABOOM) AniId = "Kaboom";
	else if (Type == EFFECT_TYPE_BREAK_BRICK) AniId = "BrickCrumb";
	else if (Type == EFFECT_TYPE_1UP) AniId = "1up";
	else if (Type == EFFECT_TYPE_TRANSFORM) AniId = "Transform";
	{ Sprite->Play(AniId); Sprite->RenderAt(Location.X, Location.Y); }
}

void AEffects::Reset()
{
	Ax = 0;
	Ay = 0;
	Point = 0;
	Type = EFFECT_TYPE_NONE;
	ExistStartMs = (ULONGLONG)-1;
}

void AEffects::Play(float X, float Y, int InType, int InPoint, float InAx, float InAy)
{
	if (InType == EFFECT_TYPE_NONE)
	{
		Reset();
		return;
	}
	SetActorLocation(FVector2D(X, Y));
	Type = InType;
	Point = InPoint;
	Ax = InAx;
	Ay = InAy;
	ExistStartMs = FGameClock::NowMs();
	if (Type == EFFECT_TYPE_BREAK_BRICK)
	{
		Velocity.X = (float)(-100 + rand() % 200) / 700;
		Velocity.Y = (float)(-100 + rand() % 200) / 1000;
		Ay = EFFECT_CRUMB_GRAVITY;
	}
	if (Type == EFFECT_TYPE_POINT && Point != 0)
		UPlatformerGameInstance::Get().AddScore(Point);
	else if (Type == EFFECT_TYPE_1UP)
	{
		UPlatformerGameInstance::Get().AddLives(1);
		FAudioSystem::Get().Play("OneUp");
	}
}

FEffectPool& FEffectPool::Get()
{
	static FEffectPool Instance;
	return Instance;
}

void FEffectPool::Init()
{
	if (bInit) return;
	UWorld* World = FItemFactory::GetPlayWorld();
	if (World == nullptr) return;
	for (int i = 0; i < PoolSize; i++) Effects.push_back(World->SpawnActor<AEffects>()->GetHandle());
	bInit = true;
}

AEffects* FEffectPool::Acquire()
{
	if (Effects.empty()) Init();
	UWorld* World = FItemFactory::GetPlayWorld();
	while (!Effects.empty())
	{
		FActorHandle Handle = Effects.front();
		Effects.pop_front();
		AEffects* Effect = World != nullptr ? World->ResolveAs<AEffects>(Handle) : nullptr;
		if (Effect == nullptr) continue;	// gone (never expected: pool effects are never destroyed)
		Effects.push_back(Handle);
		return Effect;
	}
	return nullptr;
}

void FEffectPool::Play(float X, float Y, int Type, int Point, float Ax, float Ay)
{
	if (AEffects* Effect = Acquire()) Effect->Play(X, Y, Type, Point, Ax, Ay);
}

void FEffectPool::SpawnBrickCrumbs(float X, float Y)
{
	FAudioSystem::Get().Play("Break");
	for (int i = 0; i < 4; i++) Play(X, Y, EFFECT_TYPE_BREAK_BRICK, 0);
}

void FEffectPool::Reset()
{
	bInit = false;
	Effects.clear();
}
