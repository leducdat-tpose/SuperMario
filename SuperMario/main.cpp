/* =============================================================
	INTRODUCTION TO GAME PROGRAMMING SE102

	SAMPLE 05 - SCENE MANAGER

	This sample illustrates how to:

		1/ Read scene (textures, sprites, animations and objects) from files
		2/ Handle multiple scenes in game

	Key classes/functions:
		CScene
		CPlayScene


HOW TO INSTALL Microsoft.DXSDK.D3DX
===================================
1) Tools > NuGet package manager > Package Manager Console
2) execute command :  Install-Package Microsoft.DXSDK.D3DX


================================================================ */

#include <windows.h>
#include <d3d10.h>
#include <d3dx10.h>
#include <list>

#include "debug.h"
#include "Game.h"
#include "AutomationDriver.h"
#include "GameClock.h"
#include "DebugOverlay.h"
#include "InputRecorder.h"
#include "StateLog.h"
#include "ObjectPool.h"
#include "PlayScene.h"
#include "GameObject.h"
#include "Textures.h"
#include "Animation.h"
#include "Animations.h"
#include "PlayScene.h"

#include "Mario.h"
#include "Brick.h"
#include "Goomba.h"
#include "Coin.h"
#include "Platform.h"

#include "SampleKeyEventHandler.h"

#include "AssetIDs.h"

#define WINDOW_CLASS_NAME L"SuperMario"
#define MAIN_WINDOW_TITLE L"SuperMario"
#define WINDOW_ICON_PATH L"mario.ico"

#define BACKGROUND_COLOR D3DXCOLOR(0/255, 0/255, 0/255, 0.0f)

// Fixed-size, non-maximisable window: the swap chain is never resized, so the client area must stay
// exactly VIEW_* x scale.
#define GAME_WINDOW_STYLE (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX))

LPGAME game;

LRESULT CALLBACK WinProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
{
	switch (message) {
	case WM_DESTROY:
		PostQuitMessage(0);
		break;
	default:
		return DefWindowProc(hWnd, message, wParam, lParam);
	}

	return 0;
}

/*
	Update world status for this frame
	dt: time period between beginning of last frame and beginning of this frame
*/
void Update(DWORD dt)
{
	CGame::GetInstance()->GetCurrentScene()->Update(dt);
}

/*
	Render a frame
*/
void Render()
{
	CGame* g = CGame::GetInstance();

	ID3D10Device* pD3DDevice = g->GetDirect3DDevice();
	IDXGISwapChain* pSwapChain = g->GetSwapChain();
	ID3D10RenderTargetView* pRenderTargetView = g->GetRenderTargetView();
	ID3DX10Sprite* spriteHandler = g->GetSpriteHandler();

	pD3DDevice->ClearRenderTargetView(pRenderTargetView, BACKGROUND_COLOR);

	spriteHandler->Begin(D3DX10_SPRITE_SORT_TEXTURE);

	FLOAT NewBlendFactor[4] = { 0,0,0,0 };
	pD3DDevice->OMSetBlendState(g->GetAlphaBlending(), NewBlendFactor, 0xffffffff);

	CGame::GetInstance()->GetCurrentScene()->Render();
	FDebugOverlay::Get()->Render();
	
	spriteHandler->End();
	FAutomationDriver::Get()->AfterRender();
	pSwapChain->Present(0, 0);
}

HWND CreateGameWindow(HINSTANCE hInstance, int nCmdShow, int ScreenWidth, int ScreenHeight)
{
	WNDCLASSEX wc;
	wc.cbSize = sizeof(WNDCLASSEX);

	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.hInstance = hInstance;

	wc.lpfnWndProc = (WNDPROC)WinProc;
	wc.cbClsExtra = 0;
	wc.cbWndExtra = 0;
	wc.hIcon = (HICON)LoadImage(hInstance, WINDOW_ICON_PATH, IMAGE_ICON, 0, 0, LR_LOADFROMFILE);
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
	wc.lpszMenuName = NULL;
	wc.lpszClassName = WINDOW_CLASS_NAME;
	wc.hIconSm = NULL;

	RegisterClassEx(&wc);

	HWND hWnd =
		CreateWindow(
			WINDOW_CLASS_NAME,
			MAIN_WINDOW_TITLE,
			GAME_WINDOW_STYLE,
			CW_USEDEFAULT,
			CW_USEDEFAULT,
			ScreenWidth,
			ScreenHeight,
			NULL,
			NULL,
			hInstance,
			NULL);

	if (!hWnd)
	{
		OutputDebugString(L"[ERROR] CreateWindow failed");
		DWORD ErrCode = GetLastError();
		return FALSE;
	}

	ShowWindow(hWnd, nCmdShow);
	UpdateWindow(hWnd);

	return hWnd;
}

// Fixed simulation step. Gameplay constants were tuned for ~16 ms frames (GetTickCount64 ticks in
// ~15.6 ms steps), so 16 ms keeps the feel.
#define FIXED_STEP_MS 16
// At most this many steps per rendered frame; time beyond that is dropped (after a stall, the game
// slows down instead of jumping or tunnelling through walls).
#define MAX_STEPS_PER_FRAME 4

// One simulation step. Input is processed only on the first step of a rendered frame; the other
// steps are recorded as "no input" frames so a replay runs them the same way.
// Game time (FGameClock) advances with the world and stops while the game is paused.
static void RunStep(DWORD dt, bool bProcessInput, DWORD frameMs)
{
	if (CGame::GetInstance()->GetIsPauseGame() != 1) FGameClock::Advance(dt);
	FInputRecorder::Get()->BeginFrame(dt);
	FAutomationDriver::Get()->BeginFrame();
	FDebugOverlay::Get()->OnFrame(dt, frameMs);
	if (bProcessInput) CGame::GetInstance()->ProcessKeyboard();
	else FInputRecorder::Get()->MarkNoInput();
	FInputRecorder::Get()->EndFrame();
	Update(dt);
	FStateLog::Get()->WriteFrame();
}

int Run()
{
	MSG msg;
	int done = 0;
	ULONGLONG lastTime = GetTickCount64();
	ULONGLONG accumulator = 0;
	FAutomationDriver* automation = FAutomationDriver::Get();
	bool bScripted = automation->IsActive();
	CGame* game = CGame::GetInstance();

	while (!done)
	{
		// Drain the whole message queue so WM_QUIT is seen on the frame it is posted.
		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT) done = 1;

			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		if (done) break;

		if (bScripted && automation->GetSimulatedFrameMs() == 0)
		{
			// Scripted and replayed runs: one step per frame, dt from the driver, no sleeping.
			DWORD scriptedDt = FAutomationDriver::Get()->GetNextFrameDt();
			RunStep(scriptedDt, true, scriptedDt);
			Render();
			game->SwitchScene();
			continue;
		}

		// Real time, or simulated frame lengths when a script tests this loop (--frame-ms).
		ULONGLONG now = bScripted ? lastTime + automation->GetSimulatedFrameMs() : GetTickCount64();
		DWORD frameMs = (DWORD)(now - lastTime);
		accumulator += now - lastTime;
		lastTime = now;
		if (accumulator > FIXED_STEP_MS * MAX_STEPS_PER_FRAME) accumulator = FIXED_STEP_MS * MAX_STEPS_PER_FRAME;

		if (accumulator < FIXED_STEP_MS)
		{
			Sleep(1);
			continue;
		}

		bool bFirstStep = true;
		while (accumulator >= FIXED_STEP_MS)
		{
			RunStep(FIXED_STEP_MS, bFirstStep, frameMs);
			bFirstStep = false;
			accumulator -= FIXED_STEP_MS;
			// A scene switch takes effect after the frame; do not keep simulating the old scene.
			if (game->IsSceneSwitchPending()) { accumulator = 0; break; }
		}
		Render();
		game->SwitchScene();
	}

	return 1;
}

int WINAPI WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine,
	_In_ int nCmdShow
) {
	FAutomationDriver* automation = FAutomationDriver::Get();
	EAutomationInit automationInit = automation->InitFromCommandLine();
	if (automationInit == EAutomationInit::Failed)
	{
		// --script was given but cannot run: never fall back to an interactive, focused game.
		automation->Shutdown();
		return 2;
	}
	bool bScripted = automationInit == EAutomationInit::Scripted;
	// A scripted run must not steal focus from the user.
	if (bScripted) nCmdShow = SW_SHOWNOACTIVATE;
	// Game time is always the sum of the dt given to Update (see RunFrame).
	FGameClock::EnableVirtualTime();

	// Draw at real pixels on high-DPI screens, and pick the integer scale from the system DPI.
	// System-aware (not per-monitor): on a monitor with another DPI Windows rescales the window.
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
	UINT dpi = GetDpiForSystem();
	int viewScale = max(1, (int)(VIEW_SCALE * dpi / 96.0f + 0.5f));

	HWND hWnd = CreateGameWindow(hInstance, nCmdShow, SCREEN_WIDTH, SCREEN_HEIGHT);

	SetDebugWindow(hWnd);
	game = CGame::GetInstance();
	game->Init(hWnd, hInstance);

	game->InitKeyboard();

	game->Load(L"mario-sample.txt");

	// Size the window so its client area is exactly the view at VIEW_SCALE (sharp integer scaling).
	RECT windowRect = { 0, 0, VIEW_WIDTH * viewScale, VIEW_HEIGHT * viewScale };
	AdjustWindowRectExForDpi(&windowRect, GAME_WINDOW_STYLE, FALSE, 0, dpi);
	SetWindowPos(hWnd, 0, 0, 0, windowRect.right - windowRect.left, windowRect.bottom - windowRect.top, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER | (bScripted ? SWP_NOACTIVATE : 0));

	Run();

	automation->Shutdown();
	return 0;
}