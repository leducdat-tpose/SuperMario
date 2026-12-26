#include "Coverage.h"
#include "Mario.h"
#include "HiddenButton.h"
#include "CheckFall.h"
#include "ItemFactory.h"
#include "World.h"

void CHiddenButton::Render()
{
	if (!enable) return;
	int aniId = ID_ANI_HIDDENBUTTON;
	if (isClicked)
	{
		aniId = ID_ANI_HIDDENBUTTON_CLICKED;
	}
	CAnimations::GetInstance()->Get(aniId)->Render(x, y);
	RenderBoundingBox();
}
void CHiddenButton::Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects)
{
	UpdateCheckFall();
	//if (!enable) return;
	//if (isClicked == false) return;
	if (enable && isClicked)
	{
		if (FGameClock::NowMs() - unenable_start > HIDDENBUTTON_UNENABLE_TIME)
		{
			enable = false;
			unenable_start = -1;
		}
	}
	CGameObject::Update(dt, coObjects);
	CCollision::GetInstance()->Process(this, dt, coObjects);
}
void CHiddenButton::GetBoundingBox(float& l, float& t, float& r, float& b)
{
	l = x - HIDDENBUTTON_BBOX_WIDTH / 2;
	t = y - HIDDENBUTTON_BBOX_HEIGHT / 2;
	r = l + HIDDENBUTTON_BBOX_WIDTH;
	b = t + HIDDENBUTTON_BBOX_HEIGHT;
}
void CHiddenButton::OnCollisionWith(LPCOLLISIONEVENT e) {};
void CHiddenButton::SetIsClicked(bool isClicked)
{
	if (this->isClicked) return;
	this->isClicked = isClicked;
	if (this->isClicked) unenable_start = FGameClock::NowMs();
}
bool CHiddenButton::GetIsClicked()
{
	return this->isClicked;
}
ACheckFall* CHiddenButton::GetCheckFall() const
{
	UWorld* World = FItemFactory::GetPlayWorld();
	return World != nullptr ? World->ResolveAs<ACheckFall>(checkfall) : nullptr;
}

void CHiddenButton::AddCheckFall()
{
	checkfall = SpawnCheckFall(this->x, this->y, HIDDENBUTTON_BBOX_WIDTH/2, HIDDENBUTTON_BBOX_HEIGHT/2);
	if (ACheckFall* sensor = GetCheckFall()) sensor->SetEnabled(true);
	else DebugOut(L"[ERROR] Can't spawn check fall from HiddenButton!");
}

void CHiddenButton::UpdateCheckFall()
{
	ACheckFall* sensor = GetCheckFall();
	if (sensor == nullptr || sensor->IsEnabled() == false) return;
	if (sensor->GetY() - this->y > 10.0f)
	{
		sensor->SetEnabled(false);
		this->SetEnable(true);
	}
	
}

// Moved from CMario::OnCollisionWithHiddenButton: pressed when the player lands on it.
void CHiddenButton::OnPressed(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.HiddenButton");
	SetIsClicked(true);
}

void CHiddenButton::OnTouched(CMario* Player, CCollisionEvent* Event)
{
	COVERAGE("Mario.HiddenButton");
}
