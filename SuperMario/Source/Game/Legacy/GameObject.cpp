#include "GameplayInterfaces.h"
#include <d3dx9.h>
#include <algorithm>


#include "debug.h"
#include "Textures.h"
#include "Game.h"
#include "GameObject.h"
#include "DebugIds.h"
#include "Sprites.h"

CGameObject::CGameObject()
{
	debugId = FDebugIds::Next();
	x = y = 0;
	vx = vy = 0;
	nx = 1;
	state = -1;
	dynamicObject = 0;
	enable = true;
	isDeleted = false;
}

void CGameObject::RenderBoundingBox()
{
	if (CGame::GetInstance()->GetIsDisplayBoundingBox() == -1) return;
	D3DXVECTOR3 p(x, y, 0);
	RECT rect;

	LPTEXTURE bbox = CTextures::GetInstance()->Get(ID_TEX_BBOX);

	float l, t, r, b;

	GetBoundingBox(l, t, r, b);
	rect.left = 0;
	rect.top = 0;
	rect.right = (int)r - (int)l;
	rect.bottom = (int)b - (int)t;

	float cx, cy;
	CGame::GetInstance()->GetCamPos(cx, cy);

	CGame::GetInstance()->Draw(x - cx, y - cy, bbox, &rect, BBOX_ALPHA);
}

CGameObject::CGameObject(ENoDebugId)
{
	x = y = 0;
	vx = vy = 0;
	nx = 1;
	state = -1;
	dynamicObject = 0;
	enable = true;
	isDeleted = false;
	debugId = 0;
}

CGameObject::~CGameObject()
{

}
FDamageEvent MakeDamageEvent(EDamageType Type, CGameObject* Causer, const CCollisionEvent* Event)
{
	FDamageEvent Damage;
	Damage.Type = Type;
	Damage.CauserState = Causer->GetState();
	Causer->GetPosition(Damage.CauserX, Damage.CauserY);
	Damage.CauserDirection = Causer->GetDirection();
	Damage.NormalX = Event->nx;
	Damage.NormalY = Event->ny;
	return Damage;
}
