#include "DebugOverlay.h"

#include <cstdio>

#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "PlayScene.h"
#include "World.h"

FDebugOverlay* FDebugOverlay::Get()
{
	static FDebugOverlay Instance;
	return &Instance;
}

void FDebugOverlay::OnFrame(DWORD Dt, DWORD RawDt)
{
	LastDt = Dt;
	LastRawDt = RawDt;
	// Exponential moving average so the FPS number is readable.
	SmoothedDt = (SmoothedDt == 0.0f) ? (float)Dt : SmoothedDt * 0.9f + (float)Dt * 0.1f;
}

void FDebugOverlay::Render()
{
	if (!bVisible) return;

	ID3DX10Font* Font = FRenderer::Get().GetFont();
	if (Font == nullptr) return;

	int ObjectCount = -1;
	if (CPlayScene* Scene = CPlayScene::GetCurrent())
	{
		ObjectCount = 0;
		if (UWorld* World = Scene->GetWorld())
			World->ForEachActor([&ObjectCount](const AActor* Actor) { if (Actor->IsGameplayObject()) ObjectCount++; });
	}

	char Text[128];
	float Fps = SmoothedDt > 0.0f ? 1000.0f / SmoothedDt : 0.0f;
	// RAW is the measured frame time before the clamp; it differs from DT only after a stall.
	sprintf_s(Text, "DT %lu RAW %lu  FPS %.0f  OBJ %d", (unsigned long)LastDt, (unsigned long)LastRawDt, Fps, ObjectCount);

	// Shadow first, then the text, so it stays readable on any background.
	RECT Shadow = { 3, 3, VIEW_WIDTH, 20 };
	RECT Front = { 2, 2, VIEW_WIDTH, 20 };
	Font->DrawTextA(FRenderer::Get().GetSpriteHandler(), Text, -1, &Shadow, DT_LEFT | DT_NOCLIP, D3DXCOLOR(0.0f, 0.0f, 0.0f, 1.0f));
	Font->DrawTextA(FRenderer::Get().GetSpriteHandler(), Text, -1, &Front, DT_LEFT | DT_NOCLIP, D3DXCOLOR(1.0f, 1.0f, 0.2f, 1.0f));
}
