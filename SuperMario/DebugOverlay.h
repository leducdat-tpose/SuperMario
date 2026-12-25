#pragma once

#include <windows.h>

/*
	FDebugOverlay - small text panel in the top-left corner: frame time, FPS and object count.
	Toggled with the O key (debug builds). Drawn inside the sprite batch, after the scene.
*/
class FDebugOverlay
{
public:
	static FDebugOverlay* Get();

	void Toggle() { bVisible = !bVisible; }
	bool IsVisible() const { return bVisible; }

	// Called once per frame with the dt given to Update and the measured dt before clamping.
	void OnFrame(DWORD Dt, DWORD RawDt);
	void Render();

private:
	FDebugOverlay() = default;

	bool bVisible = false;
	DWORD LastDt = 0;
	DWORD LastRawDt = 0;
	float SmoothedDt = 0.0f;
};
