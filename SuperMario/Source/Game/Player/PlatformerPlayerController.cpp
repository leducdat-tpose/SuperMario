#include "PlatformerPlayerController.h"

#include <algorithm>

#include "DebugOverlay.h"
#include "Game.h"
#include "Mario.h"
#include "OverGameMenu.h"
#include "PlayScene.h"
#include "debug.h"

static const char* const AllActions[] = {
	"Left", "Right", "Up", "Down", "Jump", "Run", "Start",
	"Debug.Small", "Debug.Big", "Debug.Tail", "Debug.Die", "Debug.SecretRoom", "Debug.BoundingBoxes",
	"Debug.Overlay", "Debug.WorldMap", "Debug.Position"
};

void APlatformerPlayerController::MakeDefaultInputMap(FInputMap& Map)
{
	Map.AddMapping("Left", DIK_LEFT);
	Map.AddMapping("Right", DIK_RIGHT);
	Map.AddMapping("Up", DIK_UP);
	Map.AddMapping("Down", DIK_DOWN);
	Map.AddMapping("Jump", DIK_S);
	Map.AddMapping("Run", DIK_A);
	Map.AddMapping("Start", DIK_W);
	Map.AddMapping("Debug.Small", DIK_1);
	Map.AddMapping("Debug.Big", DIK_2);
	Map.AddMapping("Debug.Tail", DIK_3);
	Map.AddMapping("Debug.Die", DIK_0);
	Map.AddMapping("Debug.SecretRoom", DIK_U);
	Map.AddMapping("Debug.BoundingBoxes", DIK_I);
	Map.AddMapping("Debug.Overlay", DIK_O);
	Map.AddMapping("Debug.WorldMap", DIK_P);
	Map.AddMapping("Debug.Position", DIK_T);
}

void APlatformerPlayerController::SetupInputComponent()
{
	for (const char* Action : AllActions)
	{
		std::string Name = Action;
		InputComponent->BindAction(Name, EInputEvent::Pressed, [this, Name]() { OnPressed(Name); });
		InputComponent->BindAction(Name, EInputEvent::Released, [this, Name]() { OnReleased(Name); });
	}
}

CPlayScene* APlatformerPlayerController::GetScene() const
{
	return dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
}

AMario* APlatformerPlayerController::GetMario() const
{
	CPlayScene* Scene = GetScene();
	return Scene != nullptr ? Scene->GetMario() : nullptr;
}

void APlatformerPlayerController::InputKey(int Key, EInputEvent Event)
{
	if (Event == EInputEvent::Released && CGame::GetInstance()->GetIsPauseGame() == 1)
	{
		if (std::find(KeyUpsWhilePaused.begin(), KeyUpsWhilePaused.end(), Key) == KeyUpsWhilePaused.end())
			KeyUpsWhilePaused.push_back(Key);
		return;
	}
	APlayerController::InputKey(Key, Event);
}

void APlatformerPlayerController::OnPressed(const std::string& Action)
{
	CGame* Game = CGame::GetInstance();
	CPlayScene* Scene = GetScene();
	if (Scene == nullptr) return;
	AMario* Mario = Scene->GetMario();
	if (Scene->GetId() == SCENE_TITLE)
	{
		if (Action == "Start") Game->InitiateSwitchScene(SCENE_INTRO);
		return;
	}
	if (Game->GetIsGameOver() == 1)
	{
		AOverGameMenu* Menu = Scene->GetGameOverMenu();
		if (Action == "Up") Menu->ChooseOption(OPTION_CONTINUE);
		else if (Action == "Down") Menu->ChooseOption(OPTION_END);
		else if (Action == "Start") Menu->RunOption();
		return;
	}
	if (Scene->GetId() == SCENE_INTRO)
	{
		CPath* CurrentPath = Scene->GetCurrentPath();
		if (CurrentPath == nullptr) return;
		if (Action == "Up") Scene->UpdateCurrentIdPath(CurrentPath->GetDirectUp());
		else if (Action == "Down") Scene->UpdateCurrentIdPath(CurrentPath->GetDirectDown());
		else if (Action == "Right") Scene->UpdateCurrentIdPath(CurrentPath->GetDirectRight());
		else if (Action == "Left") Scene->UpdateCurrentIdPath(CurrentPath->GetDirectLeft());
		else if (Action == "Jump")
		{
			if (CurrentPath->GetSceneId() == 0) return;
			Game->InitiateSwitchScene(CurrentPath->GetSceneId());
		}
		return;
	}
	// While paused only the pause key works.
	if (Game->GetIsPauseGame() == 1 && Action != "Start") return;
	if (Action == "Down") Mario->SetState(MARIO_STATE_SIT);
	else if (Action == "Jump")
	{
		Mario->bKeyJumpDown = true;
		if (Mario->GetLevel() == MARIO_LEVEL_RACCOON)
		{
			Mario->StartAllowFly();
			if (!Mario->IsFlying() && Mario->IsFlyAllowed()) Mario->StartFly();
		}
		Mario->SetState(MARIO_STATE_JUMP);
	}
	else if (Action == "Run") Mario->bKeyRunDown = true;
	else if (Action == "Start")
	{
		// Pausing stops the world in CPlayScene::Update and the game clock in UGameEngine.
		Game->PauseGame();
		if (Game->GetIsPauseGame() != 1)
		{
			// Resumed: deliver the releases that happened during the pause.
			std::vector<int> Pending;
			Pending.swap(KeyUpsWhilePaused);
			for (int Key : Pending)
			{
				if (!Game->IsKeyDown(Key)) InputKey(Key, EInputEvent::Released);
			}
		}
	}
	else OnDebugAction(Action, Mario);
}

// Cheats and debug views; Debug builds only.
void APlatformerPlayerController::OnDebugAction(const std::string& Action, AMario* Mario)
{
#ifdef _DEBUG
	if (Action == "Debug.Small") Mario->SetLevel(MARIO_LEVEL_SMALL);
	else if (Action == "Debug.Big") Mario->SetLevel(MARIO_LEVEL_BIG);
	else if (Action == "Debug.Tail") Mario->SetLevel(MARIO_LEVEL_RACCOON);
	else if (Action == "Debug.Die") Mario->SetState(MARIO_STATE_DIE);
	else if (Action == "Debug.SecretRoom") Mario->SetPlayerPosition(2264.0f, 64.0f);	// secret room of scene 1
	else if (Action == "Debug.BoundingBoxes") CGame::GetInstance()->OnOffDisplayBoundingBox();
	else if (Action == "Debug.Overlay") FDebugOverlay::Get()->Toggle();
	else if (Action == "Debug.WorldMap") CGame::GetInstance()->InitiateSwitchScene(SCENE_INTRO);	// skip to world map
	else if (Action == "Debug.Position") DebugOut(L"Mario's position X: %f\n", Mario->GetPlayerX());
#else
	(void)Action;
	(void)Mario;
#endif
}

void APlatformerPlayerController::OnReleased(const std::string& Action)
{
	CPlayScene* Scene = GetScene();
	if (Scene == nullptr || Scene->GetId() == SCENE_INTRO) return;
	AMario* Mario = Scene->GetMario();
	if (Action == "Jump")
	{
		Mario->bKeyJumpDown = false;
		Mario->SetState(MARIO_STATE_RELEASE_JUMP);
	}
	else if (Action == "Down") Mario->SetState(MARIO_STATE_SIT_RELEASE);
	else if (Action == "Run")
	{
		Mario->bKeyRunDown = false;
		if (Mario->GetHeldKoopas() != nullptr) Mario->ReleaseKoopas();
		if (Mario->GetLevel() == MARIO_LEVEL_RACCOON) Mario->SetAttackDone(false);
	}
}

void APlatformerPlayerController::ProcessHeldInput(const std::function<bool(int)>& IsKeyDown)
{
	CPlayScene* Scene = GetScene();
	if (Scene == nullptr || Scene->GetId() == SCENE_INTRO) return;
	AMario* Mario = Scene->GetMario();
	// No movement input while paused (key releases are still handled).
	if (CGame::GetInstance()->GetIsPauseGame() == 1) return;
	auto Held = [&](const char* Action) { return InputMap.IsActionDown(Action, IsKeyDown); };
	bool bCanAttack = Mario->IsAttackDone() == false && Mario->GetLevel() == MARIO_LEVEL_RACCOON;
	if (Held("Right"))
	{
		if (Held("Run"))
		{
			if (bCanAttack) Mario->StartAttack();
			else Mario->SetState(MARIO_STATE_RUNNING_RIGHT);
		}
		else Mario->SetState(MARIO_STATE_WALKING_RIGHT);
	}
	else if (Held("Left"))
	{
		if (Held("Run"))
		{
			if (bCanAttack) Mario->StartAttack();
			else Mario->SetState(MARIO_STATE_RUNNING_LEFT);
		}
		else Mario->SetState(MARIO_STATE_WALKING_LEFT);
	}
	else
	{
		Mario->SetState(MARIO_STATE_IDLE);
		if (Held("Run") && bCanAttack) Mario->StartAttack();
	}
}
