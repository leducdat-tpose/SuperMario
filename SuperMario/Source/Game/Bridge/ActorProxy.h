#pragma once

#include "GameObject.h"
#include "GameplayInterfaces.h"
#include "EngineTypes.h"

class AActor;
class UBoxComponent;
class UWorld;

/*
	CActorProxy - lets legacy objects collide with a new-framework actor.

	One inert CGameObject per actor box, kept by CPlayScene while the actor lives and inserted into
	the legacy objects' collision targets at the place its creation id gives it (never added to the
	scene's objects: it is not updated, drawn, logged or given a debug id).

	It never keeps a raw pointer to the actor: every query resolves the actor's handle first, so a
	proxy outliving its actor (a legacy object kept it as a target, or the world freed the actor
	before the scene dropped the proxy) reports itself deleted and roleless instead of reading freed
	memory. While the actor lives, everything is read live (box, position, velocity, blocking,
	pending kill), so a change made by a legacy object earlier in the same loop is seen by the next
	one, as with legacy objects. Its gameplay roles (As...()) are the actor's.
*/
class CActorProxy : public CGameObject
{
public:
	CActorProxy(UWorld* InWorld, AActor* InActor, UBoxComponent* InBox);

	// The actor and its box while the actor lives (not pending kill), else nullptr.
	AActor* GetActor() const;
	UBoxComponent* GetBox() const;
	FActorHandle GetActorHandle() const { return Handle; }
	bool IsProxyOf(const UBoxComponent* InBox) const { return GetBox() == InBox; }
	// The actor's order key (kept, so a dead proxy still sorts in place).
	int GetOrderKeyOfActor() const { return ActorOrderKey; }
	int GetDebugIdOfActor() const { return ActorDebugId; }

	void GetBoundingBox(float& l, float& t, float& r, float& b) override;
	void Render() override {}
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects = NULL) override {}
	int IsBlocking() override;
	int IsDirectionColliable(float NormalX, float NormalY) override;
	bool IsCollisionEnabled() override;
	bool IsDeleted() const override;
	void GetSpeed(float& Vx, float& Vy) const override;
	// The actor's legacy state code (GetDebugState: a migrated class reports its legacy states, so
	// legacy code reading a target's or a damage causer's state keeps working) and live position.
	int GetState() const override;
	void GetPosition(float& X, float& Y) const override;
	float GetPositionX() const override;
	float GetPositionY() const override;

	IStompable* AsStompable() override;
	IPressable* AsPressable() override;
	IPickup* AsPickup() override;
	IBumpable* AsBumpable() override;
	IHarmful* AsHarmful() override;
	ITrigger* AsTrigger() override;
	IDamageable* AsDamageable() override;
	IHoldable* AsHoldable() override;

private:
	template <typename TRole> TRole* RoleOfActor() const { return dynamic_cast<TRole*>(GetActor()); }
	// Copies the live values into x/y/vx/vy (for code reading the fields), if the actor lives.
	void Refresh();

	UWorld* World;
	FActorHandle Handle;
	UBoxComponent* Box;	// valid only while Handle resolves (the actor owns it)
	int ActorOrderKey;
	int ActorDebugId;
	float BoxL = 0, BoxT = 0, BoxR = 0, BoxB = 0;	// last box seen
};
