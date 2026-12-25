#pragma once

#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

/*
	FAutomationDriver - drives the game from a script instead of the physical keyboard.

	Enabled with the command line:  SuperMario.exe --script <file> [--log <file>]   (CWD = SuperMario/)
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
		shot <path.png>          save this frame as PNG (backbuffer resolution); the frame is rendered
		                         after ALL commands of the frame ran, so put "wait 1" before a key
		                         change that must not show in the shot
		state [label]            write scene / player state to the log
		objects [radius]         log non-static objects within radius (default 200) of the player
		teleport <x> <y>         move the player there with zero speed (test setup)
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
	// True for the whole scripted run, also after the last command (input stays injected).
	bool IsActive() const { return bActive; }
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
	static int ParseKey(const std::string& Name);

	static FAutomationDriver* Instance;

	bool bActive = false;
	bool bFinished = false;
	std::vector<FCommand> Commands;
	size_t NextCommand = 0;
	int WaitFrames = 0;
	int Frame = 0;
	BYTE KeyStates[256] = {};
	std::vector<std::pair<int, int>> PendingReleases; // (key, frames left)
	std::vector<std::string> PendingShots;
	FILE* LogFile = nullptr;
};
