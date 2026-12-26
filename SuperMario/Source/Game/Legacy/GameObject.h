#pragma once

#include <Windows.h>
#include <d3dx10.h>
#include <vector>

#include "Animation.h"
#include "Animations.h"
#include "Sprites.h"
#include "Collision.h"
#include "Define.h"
#include "GameClock.h"

using namespace std;

class IPickup;
class IStompable;
class IDamageable;
class IBumpable;
class IHarmful;
class ITrigger;
class IPressable;
class IHoldable;

#define ID_TEX_BBOX -100		// special texture to draw object bounding box
#define BBOX_ALPHA 0.25f		// Bounding box transparency

class CGameObject
{
protected:

	float x;
	float y;

	float vx;
	float vy;

	int nx;

	int state;

	int dynamicObject;

	bool enable;

	bool isDeleted;

	// Creation order of the object, for regression logs (stable across runs of the same script).
	int debugId;
	int listOrderKey = 0;

public:
	void SetPosition(float x, float y) { this->x = x, this->y = y; }
	void SetPositionX(float x) { this->x = x; }
	void SetPositionY(float y) { this->y = y; }
	void SetSpeed(float vx, float vy) { this->vx = vx, this->vy = vy; }
	void SetIsDynamicObject(int dynamicObject) { this->dynamicObject = dynamicObject; }
	int GetIsDynamicObject() const { return this->dynamicObject; }
	void SetEnable(bool enable) { this->enable = enable; }
	void SetDirection(int nx) { this->nx = nx; }
	// Virtual (like GetSpeed, GetState, IsDeleted) so CActorProxy reports the actor's live values.
	// Redefine them with override (C4263 is on: a non-matching redefinition that hides them warns).
	virtual void GetPosition(float& x, float& y) const { x = this->x; y = this->y; }
	virtual float GetPositionX() const { return this->x; }
	virtual float GetPositionY() const { return this->y; }
	// Virtual so bridge objects (CActorProxy) can report a live value.
	virtual void GetSpeed(float& vx, float& vy) const { vx = this->vx; vy = this->vy; }
	bool IsEnable() const { return enable; }
	virtual int GetState() const { return this->state; }
	virtual void Delete() { isDeleted = true; }
	//IsDeleted is for object need to be delete
	virtual bool IsDeleted() const { return isDeleted; }
	void RenderBoundingBox();

	CGameObject();
	CGameObject(float x, float y) :CGameObject() { this->x = x; this->y = y; }
	// For bridge objects that must not take a creation id (it would shift the ids in state logs).
	enum class ENoDebugId { Tag };
	explicit CGameObject(ENoDebugId);


	virtual void GetBoundingBox(float& left, float& top, float& right, float& bottom) = 0;
	virtual void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects = NULL) {};
	virtual void Render() = 0;
	virtual void SetState(int state) { this->state = state; }

	//
	// Collision ON or OFF ? This can change depending on object's state. For example: die
	//
	virtual int IsCollidable() { return 0; };

	// Does this object currently have a collision box at all? When false it is skipped as a
	// collision target and does not scan as a source. GetBoundingBox must still write all four values.
	virtual bool IsCollisionEnabled() { return true; }

	// Should CCollision::Process scan for this object as the moving source?
	bool CanCollideAsSource() { return IsCollidable() && IsCollisionEnabled(); }

	virtual int IsCollidableInside() { return 0; };

	// When no collision has been detected (triggered by CCollision::Process)
	virtual void OnNoCollision(DWORD dt) {};

	// When collision with an object has been detected (triggered by CCollision::Process)
	virtual void OnCollisionWith(LPCOLLISIONEVENT e) {};

	// Is this object blocking other object? If YES, collision framework will automatically push the other object
	virtual int IsBlocking() { return 1; }

	virtual int IsDirectionColliable(float nx, float ny) { return 1; }

	// Gameplay roles (GameplayInterfaces.h); nullptr when the object does not have the role.
	virtual IPickup* AsPickup() { return nullptr; }
	virtual IStompable* AsStompable() { return nullptr; }
	virtual IDamageable* AsDamageable() { return nullptr; }
	virtual IBumpable* AsBumpable() { return nullptr; }
	virtual IHarmful* AsHarmful() { return nullptr; }
	virtual ITrigger* AsTrigger() { return nullptr; }
	virtual IPressable* AsPressable() { return nullptr; }
	virtual IHoldable* AsHoldable() { return nullptr; }

	virtual ~CGameObject();

	static bool IsDeleted(const LPGAMEOBJECT& o) { return o->IsDeleted(); }
	int GetDebugId() const { return debugId; }
	// Set by CPlayScene when the object is added to its list (see FDebugIds::ListOrderKeyNow).
	int GetListOrderKey() const { return listOrderKey; }
	void SetListOrderKey(int Key) { listOrderKey = Key; }
	int GetDirection() const { return nx; }
};
