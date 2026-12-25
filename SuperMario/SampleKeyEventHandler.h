#pragma once

#include "Scene.h"
#include "IntroScene.h"

class CSampleKeyHandler : public CSceneKeyHandler
{
public:
	virtual void KeyState(BYTE* states);
	virtual void OnKeyDown(int KeyCode);
	virtual void OnKeyUp(int KeyCode);
	CSampleKeyHandler(LPSCENE s) :CSceneKeyHandler(s) {};
private:
	void HandleDebugKey(int KeyCode, class CMario* mario);
};
