#pragma once

#include <string>
#include <vector>

#include "Controller.h"

class APlayerCharacter;
class CPlayScene;

/*
	APlatformerPlayerController - the player's input in every scene (replaces the legacy
	CSampleKeyHandler, same behaviour). The keys are actions of its FInputMap (MakeDefaultInputMap):
	Left, Right, Up, Down, Jump (S), Run (A), Start (W) and, in Debug builds, the cheat keys.

	A pressed action is handled by the first context that applies, in this order: the title screen
	(Start), the game over menu (Up, Down, Start), the world map (moving on the path, Jump enters
	the level), a paused game (only Start), playing (Down sits, Jump jumps/flies, Run, Start
	pauses, cheats). Keys released while paused are delivered when the game resumes (the queue
	belongs to this scene's controller, so it is dropped when the scene unloads).
*/
class APlatformerPlayerController : public APlayerController
{
public:
	// The default key bindings.
	static void MakeDefaultInputMap(FInputMap& Map);

	void InputKey(int Key, EInputEvent Event) override;
	void ProcessHeldInput(const std::function<bool(int)>& IsKeyDown) override;

protected:
	void SetupInputComponent() override;

private:
	CPlayScene* GetScene() const;
	APlayerCharacter* GetPlayerCharacter() const;
	void OnPressed(const std::string& Action);
	void OnReleased(const std::string& Action);
	void OnDebugAction(const std::string& Action, APlayerCharacter* Mario);

	// Keys released while paused; their release runs when the game resumes (the world is frozen,
	// so releasing e.g. the run key must not kick a held shell during the pause).
	std::vector<int> KeyUpsWhilePaused;
};
