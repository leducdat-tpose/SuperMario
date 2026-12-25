#pragma once

#include "GameObject.h"
#include "GameplayInterfaces.h"
#include "EngineTypes.h"

class AActor;
class UBoxComponent;

/*
	CActorProxy - lets legacy objects collide with a new-framework actor.

	One inert CGameObject per actor box, kept by CPlayScene for the actor's lifetime and inserted
	into the legacy objects' collision targets at the place its creation id gives it (never added to
	the scene's objects: it is not updated, drawn, logged or given a debug id). Everything it reports
	is read live from the actor (box, position, velocity, blocking, deleted), so a change made by a
	legacy object earlier in the same loop is seen by the next one, as with legacy objects. Its
	gameplay roles (As...()) are the actor's, so legacy handlers react to the actor as they did to
	the legacy class it replaces.
*/
class CActorProxy : public CGameObject
{
public:
	CActorProxy(AActor* InActor, UBoxComponent* InBox);

	AActor* GetActor() const { return Actor; }
	UBoxComponent* GetBox() const { return Box; }
	FActorHandle GetActorHandle() const { return Handle; }

	void GetBoundingBox(float& l, float& t, float& r, float& b) override;
	void Render() override {}
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects = NULL) override {}
	int IsBlocking() override;
	bool IsCollisionEnabled() override;
	bool IsDeleted() const override;
	void GetSpeed(float& Vx, float& Vy) const override;
	// Position fields for code that reads x/y directly.
	void Refresh();
	int GetDebugIdOfActor() const;

	IStompable* AsStompable() override;
	IPressable* AsPressable() override;
	IPickup* AsPickup() override;
	IBumpable* AsBumpable() override;
	IHarmful* AsHarmful() override;
	ITrigger* AsTrigger() override;
	IDamageable* AsDamageable() override;

private:
	AActor* Actor;
	UBoxComponent* Box;
	FActorHandle Handle;
};
