#pragma once

#include <vector>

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
	// Keys released while paused; their OnKeyUp runs when the game resumes (the world is frozen,
	// so releasing e.g. the run key must not kick a held shell during the pause).
	std::vector<int> keyUpsWhilePaused;
};
