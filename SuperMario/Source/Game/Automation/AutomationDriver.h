#pragma once

#include "InputKeys.h"
#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

#include "InputRecorder.h"

/*
	FAutomationDriver - drives the game from a script instead of the physical keyboard.

	Enabled with the command line (CWD = SuperMario/):
		SuperMario.exe --script <file>   run a script (commands below)
		SuperMario.exe --replay <file>   replay a file written with --record (dt and key events per frame)
	Options for every mode, including interactive play:
		--record <file>    write the input of every frame (FInputRecorder)
		--statelog <file>  write the game state of every frame (FStateLog)
		--statelog-full <file>  same, plus one line per object (to find what differs)
		--log <file>       automation log (default ../Saved/Automation/automation.log)
		--frame-ms <n>     scripts only: run through the real-time step loop (accumulator) as if each
		                   rendered frame took n ms; commands count simulation steps
	For the whole run the physical keyboard is ignored: key states come from the script and go
	through the same KeyState / OnKeyDown / OnKeyUp path as real input. Every frame uses a fixed
	dt of FixedFrameMs and the virtual FGameClock, so a script gives the same result on every run.

	Script commands (one per line, '#' starts a comment). Frames are numbered from 1; a frame is
	one input + Update + Render. Commands run at the start of a frame until a "wait".
		wait <frames>            the next command runs N frames later
		press <KEY>              key goes down and stays down until released
		release <KEY>            key goes up
		hold <KEY> <frames>      key goes down now and up N frames later; does NOT block, the
		                         following commands run immediately
		shot <path.png>          save this frame as PNG (backbuffer resolution); it ends the frame's
		                         commands like an implicit "wait 1", so adding or removing a shot
		                         shifts the timing of everything after it
	Note: "state" and "objects" log the state BEFORE this frame's Update; --statelog writes it AFTER.
		state [label]            write scene / player state to the log
		objects [radius]         log non-static objects within radius (default 200) of the player
		teleport <x> <y> [vx vy] move the player there with that speed (default 0) (test setup)
		expect_coverage <path>.. these COVERAGE() paths must run at least once, else the run fails
		wait_until <cond> .. <timeout frames>
		                         hold the commands until the condition holds; a timeout fails the run.
		                         Conditions: near <Type> <x> <tolerance>, state <Type> <state>,
		                         level <n>, scene <id>, onground. Type as in the state log (Koopas).
		place <id> <x> <y> [vx vy]  move an actor by its state-log id (test setup, recorded)
		kill                     the player dies
		setlevel <1|2|3>         small / big / tail form
		bbox <on|off>            bounding boxes
		overlay <on|off>         debug overlay
		spawnprobe <x> <y> [ms]  spawn an AAutomationProbe (new actor framework test) for ms (600)
		spawnrunner <x> <y> [dir] spawn an ATestRunner (movement + collision with the legacy level)
		clearenemies             every enemy leaves the level (Tools/LevelCheck: geometry only)
		(these also work in Release builds and are recorded into replays)
		quit                     exit the game (also happens after the last command)

	Key events are derived from state changes: a key pressed and released in the same frame produces
	no event, and OnKeyDown/OnKeyUp fire in DIK-code order, not script order. A key held across a
	scene switch gives the new scene no OnKeyDown (same as DirectInput).

	KEY: LEFT RIGHT UP DOWN A S W R P U T I O 0-9, or a raw DIK code written as dik:<number>.
*/

enum class EAutomationInit
{
	NotRequested,	// no --script on the command line
	Scripted,		// script loaded, run is scripted
	Failed			// --script given but it cannot be used
};
class FAutomationDriver
{
public:
	static FAutomationDriver* Get();

	static constexpr DWORD FixedFrameMs = 16;

	EAutomationInit InitFromCommandLine();
	// dt for the coming frame: FixedFrameMs for scripts, the recorded dt for replays.
	DWORD GetNextFrameDt() const;
	// Replays carry the key events of each frame in arrival order; scripts do not.
	bool HasFrameEvents() const { return bHasFrameEvents; }
	// Replay of a frame in which the keyboard could not be read: process no input at all.
	bool IsNoInputFrame() const { return bNoInputFrame; }
	const std::vector<std::pair<int, bool>>& GetFrameEvents() const { return FrameEvents; }
	// True for the whole scripted run, also after the last command (input stays injected).
	bool IsActive() const { return bActive; }
	// --hidden: a scripted or replayed run keeps its window hidden (no window, no taskbar button). The
	// game still renders every frame into the back buffer, so shots work as usual.
	bool IsHidden() const { return bHidden; }
	// --save-game <path>: tests use this save file even in a scripted run (empty: none given).
	const std::wstring& GetSaveGamePath() const { return SaveGamePath; }
	// --input-ini <path>: tests use these key bindings even in a scripted run (empty: none given).
	const std::wstring& GetInputConfigPath() const { return InputConfigPath; }
	// --mute: no sound in a normal run (automation runs never have sound).
	bool IsMuted() const { return bMuted; }
	// --sound: sound also in a scripted run (to test the audio; it never changes the game).
	bool WantsSound() const { return bSound; }
	// --fade: the level-switch fade also in a scripted run (off there, so screenshots do not depend on it).
	bool WantsFade() const { return bFade; }
	// --overlay: the menu tint (pause, game over) also in a scripted run.
	bool WantsOverlay() const { return bOverlay; }
	// Non-zero: simulate rendered frames of this length through the accumulator loop (test the loop).
	DWORD GetSimulatedFrameMs() const { return SimulatedFrameMs; }
	void Shutdown();

	// Called once per frame before input is processed: runs commands until the next wait.
	void BeginFrame();
	// Current injected key state (DirectInput layout, 0x80 = down).
	const BYTE* GetKeyStates() const { return KeyStates; }
	// Called after the scene is rendered and before Present.
	void AfterRender();

	void Log(const char* Fmt, ...);

private:
	struct FCommand
	{
		std::string Name;
		std::vector<std::string> Args;
		int Line = 0;
	};

	FAutomationDriver() = default;

	bool LoadScript(const std::wstring& Path);
	void Execute(const FCommand& Command);
	void LogState(const std::string& Label);
	void LogObjects(float Radius);
	void SaveBackBuffer(const std::string& Path);
	void CancelPendingRelease(int Key);
	void Finish(const char* Reason);
	void ReportCoverage();
	void BeginReplayFrame();
	static bool IsAction(const std::string& Name);
	bool EvaluateCondition(const FCommand& Command);
	void ExecuteAction(const FCommand& Command);
	static int ParseKey(const std::string& Name);

	static FAutomationDriver* Instance;

	bool bActive = false;
	bool bHidden = false;
	std::wstring SaveGamePath;
	std::wstring InputConfigPath;
	bool bMuted = false;
	bool bSound = false;
	bool bFade = false;
	bool bOverlay = false;
	bool bFinished = false;
	DWORD SimulatedFrameMs = 0;
	std::vector<FCommand> Commands;
	size_t NextCommand = 0;
	int WaitFrames = 0;
	int Frame = 0;
	BYTE KeyStates[FInputKeys::Count] = {};	// keyboard codes, then gamepad keys
	std::vector<std::pair<int, int>> PendingReleases; // (key, frames left)
	std::vector<std::string> PendingShots;
	FILE* LogFile = nullptr;

	std::vector<std::string> ExpectedCoverage;
	bool bWaitingUntil = false;
	FCommand WaitUntilCommand;
	int WaitUntilFramesLeft = 0;
	bool bReplay = false;
	std::vector<FReplayFrame> ReplayFrames;
	size_t NextReplayFrame = 0;
	bool bHasFrameEvents = false;
	bool bNoInputFrame = false;
	std::vector<std::pair<int, bool>> FrameEvents;
};
