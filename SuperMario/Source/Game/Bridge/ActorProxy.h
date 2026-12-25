#pragma once

#include "GameObject.h"
#include "GameplayInterfaces.h"

class AActor;
class UBoxComponent;

/*
	CActorProxy - lets legacy objects collide with a new-framework actor.

	One inert CGameObject per actor box, rebuilt each step by CPlayScene and appended to the
	legacy objects' collision targets (never added to the scene's objects: it is not updated,
	drawn, logged or given a debug id). Its box, velocity and blocking flag come from the actor's
	UBoxComponent; its gameplay roles (As...()) are the actor's, so legacy handlers react to the
	actor as they did to the legacy class it replaces.
*/
class CActorProxy : public CGameObject
{
public:
	CActorProxy(AActor* InActor, UBoxComponent* InBox);

	AActor* GetActor() const { return Actor; }

	void GetBoundingBox(float& l, float& t, float& r, float& b) override;
	void Render() override {}
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects = NULL) override {}
	int IsBlocking() override;
	bool IsCollisionEnabled() override;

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
};
