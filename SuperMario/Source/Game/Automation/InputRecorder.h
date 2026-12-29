#pragma once

#include <windows.h>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

/*
	FInputRecorder - writes the input of every frame to a replay file (--record <file>).

	Works in every mode: interactive play, scripts and replays. One line per frame:
		<frame> <dt> D:<down key codes (DIK, then gamepad keys), comma separated> E:<events in arrival order, +code / -code>
		D:! means the keyboard could not be read that frame (e.g. the window had no focus): the
		frame ran without any input processing, and a replay skips input for it too.
		[A:<automation actions, ';' separated, arguments joined with '|'>]
	for example:  42 16 D:205,31 E:+205 A:teleport|120|120
	Actions are the script commands that change the game directly (teleport, kill, ...), so a replay
	of a scripted run reproduces them.
	The file is replayed with --replay <file> (see FAutomationDriver). The file holds keys, not
	actions: a run recorded with --input-ini <ini> replays the same only with the same --input-ini.
*/
class FInputRecorder
{
public:
	static FInputRecorder* Get();

	bool Open(const std::wstring& Path);
	bool IsRecording() const { return File != nullptr; }
	void Close();

	void BeginFrame(DWORD Dt);
	// FInputKeys::Count states (keyboard, then gamepad keys).
	void SetKeyStates(const BYTE* States);
	void AddEvent(int KeyCode, bool bDown);
	// The keyboard could not be read this frame; no input was processed.
	void MarkNoInput() { bNoInput = true; }
	void AddAction(const std::string& Name, const std::vector<std::string>& Args);
	void EndFrame();

private:
	FInputRecorder() = default;

	FILE* File = nullptr;
	int Frame = 0;
	DWORD FrameDt = 0;
	std::vector<int> DownKeys;
	std::vector<std::pair<int, bool>> Events;
	std::string Actions;
	bool bNoInput = false;
};

/*
	One frame read back from a replay file.
*/
struct FReplayFrame
{
	DWORD Dt = 16;
	bool bNoInput = false;
	std::vector<int> DownKeys;
	std::vector<std::pair<int, bool>> Events;	// (key, down) in arrival order
	std::vector<std::vector<std::string>> Actions;	// name followed by arguments
};

// Parses a file written by FInputRecorder. Returns false, with a reason in OutError, when the file
// cannot be read or is not a valid v1 replay (wrong header, frame numbers out of sequence, bad fields).
bool LoadReplayFile(const std::wstring& Path, std::vector<FReplayFrame>& OutFrames, std::string& OutError);
