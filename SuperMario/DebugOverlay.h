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

	// Called once per frame with the dt given to Update.
	void OnFrame(DWORD Dt);
	void Render();

private:
	FDebugOverlay() = default;

	bool bVisible = false;
	DWORD LastDt = 0;
	float SmoothedDt = 0.0f;
};
