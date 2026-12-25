#pragma once

#include <windows.h>

/*
	UGameEngine - owns the window and the main loop (the plan's Engine/Engine layer).

	Init creates the window, Direct3D, input and loads the game; Run is the loop: fixed 16 ms
	simulation steps (RunStep) through an accumulator, one Render per loop, scene switches after the
	frame. Scripted and replayed runs (FAutomationDriver) do one step per frame with the driver's dt.
*/
class UGameEngine
{
public:
	// Fixed simulation step. Gameplay constants were tuned for ~16 ms frames (GetTickCount64 ticks in
	// ~15.6 ms steps), so 16 ms keeps the feel.
	static constexpr DWORD FixedStepMs = 16;
	// At most this many steps per rendered frame; time beyond that is dropped (after a stall, the game
	// slows down instead of jumping or tunnelling through walls).
	static constexpr DWORD MaxStepsPerFrame = 4;

	// Returns 0 on success, or the process exit code to use (2 = bad automation arguments).
	int Init(HINSTANCE hInstance, int nCmdShow);
	int Run();
	void Shutdown();

private:
	void RunStep(DWORD dt, bool bProcessInput, DWORD frameMs);
	void Render();
};
