#pragma once
#include "GameObject.h"
#include "IntroScene.h"
#include "PlayScene.h"

#define OPTION_CONTINUE	100
#define OPTION_END			200

class COverGameMenu : public CGameObject
{
private:
	int option;
	CIntroSceneEntity* selectOption;
	// selectOption is owned by the scene once added; add it exactly once (it hides itself while disabled).
	bool bSelectOptionAdded = false;
	CPlayScene* playScene = (LPPLAYSCENE)CGame::GetInstance()->GetCurrentScene();
public:
	COverGameMenu(float x, float y):CGameObject(x,y)
	{
		enable = false;
		option = OPTION_CONTINUE;
		selectOption = new CIntroSceneEntity(x - 15, y + 12, ENTITY_TYPE_SELECT_OPTION);
		selectOption->SetEnable(false);
	}
	void Render();
	void Update(DWORD dt, vector<LPGAMEOBJECT>* coObjects);
	// No collision box: never collides (the empty box used to leave garbage values).
	void GetBoundingBox(float& l, float& t, float& r, float& b) { l = r = x; t = b = y; }
	bool IsCollisionEnabled() override { return false; }
	void ChooseOption(int option)
	{
		this->option = option;
		if (option == OPTION_END)
			selectOption->SetPosition(x - 15, y + 20);
		else selectOption->SetPosition(x - 15, y + 12);
	}
	void RunOption();
};
