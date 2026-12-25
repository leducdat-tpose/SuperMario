#pragma once

#include <windows.h>
#include <cstdio>
#include <string>
#include <vector>

/*
	FAutomationDriver - drives the game from a script instead of the physical keyboard.

	Enabled with the command line:  SuperMario.exe --script <file> [--log <file>]
	While a script runs, the physical keyboard is ignored: key states come from the script and go
	through the same KeyState / OnKeyDown / OnKeyUp path as real input.

	Script commands (one per line, '#' starts a comment, a frame = one Update + Render):
		wait <frames>            advance N frames
		press <KEY>              hold a key down until released
		release <KEY>            release a key
		hold <KEY> <frames>      press, wait N frames, release
		shot <path.png>          save the frame rendered at this point as PNG (backbuffer resolution)
		state [label]            write scene / player state to the log
		quit                     exit the game

	KEY: LEFT RIGHT UP DOWN A S W R P U T I 0-9, or a raw DIK code as a number.
*/
class FAutomationDriver
{
public:
	static FAutomationDriver* Get();

	// Parses the command line; returns true when a script was loaded.
	bool InitFromCommandLine();
	bool IsActive() const { return bActive; }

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
	void SaveBackBuffer(const std::string& Path);
	static int ParseKey(const std::string& Name);

	static FAutomationDriver* Instance;

	bool bActive = false;
	std::vector<FCommand> Commands;
	size_t NextCommand = 0;
	int WaitFrames = 0;
	int Frame = 0;
	BYTE KeyStates[256] = {};
	std::vector<std::pair<int, int>> PendingReleases; // (key, frames left)
	std::vector<std::string> PendingShots;
	FILE* LogFile = nullptr;
};
