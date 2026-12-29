#include "GameEngine.h"

#include <d3d10.h>
#include <d3dx10.h>
#include <timeapi.h>

#pragma comment(lib, "winmm.lib")

#include "debug.h"
#include "GameInstance.h"
#include "Level.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "AutomationDriver.h"
#include "GameClock.h"
#include "DebugOverlay.h"
#include "InputRecorder.h"
#include "StateLog.h"
#include "InputConfig.h"
#include "InputMap.h"
#include "PlatformerPlayerController.h"
#include "AudioSystem.h"
#include "SaveGame.h"
#include "AssetIDs.h"
#include "Hud.h"

#define WINDOW_CLASS_NAME L"SuperMario"
#define MAIN_WINDOW_TITLE L"SuperMario"
#define WINDOW_ICON_PATH L"mario.ico"

#define BACKGROUND_COLOR D3DXCOLOR(0/255, 0/255, 0/255, 0.0f)

// Fixed-size, non-maximisable window: the swap chain is never resized, so the client area must stay
// exactly VIEW_* x scale.
#define GAME_WINDOW_STYLE (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX))

static LRESULT CALLBACK WinProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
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

static HWND CreateGameWindow(HINSTANCE hInstance, int nCmdShow, int ScreenWidth, int ScreenHeight)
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

// Key bindings from Content/Config/Input.ini over the defaults. Like the save game, only a normal
// interactive run reads it (scripts and replays name the default keys), unless --input-ini names one.
static void LoadInputConfig(FAutomationDriver* Automation, bool bNormalRun)
{
	FInputConfig& Config = FInputConfig::Get();
	std::wstring Path = Automation->GetInputConfigPath();
	if (Path.empty())
	{
		if (!bNormalRun) return;
		Path = L"Content/Config/Input.ini";
	}
	if (!Config.LoadFile(Path))
	{
		if (!Automation->GetInputConfigPath().empty()) DebugOut(L"[ERROR] Cannot read %s\n", Path.c_str());
		return;	// no file: the default keys
	}
	FInputMap Defaults;
	APlatformerPlayerController::MakeDefaultInputMap(Defaults);
	std::vector<std::string> Errors = Config.GetErrors();
	Config.ApplyTo(Defaults, &Errors);
	for (const std::string& Error : Errors) DebugOut(L"[WARNING] %s: %hs\n", Path.c_str(), Error.c_str());
	DebugOut(L"[INFO] Key bindings from %s\n", Path.c_str());
}

int UGameEngine::Init(HINSTANCE hInstance, int nCmdShow)
{
	FAutomationDriver* automation = FAutomationDriver::Get();
	EAutomationInit automationInit = automation->InitFromCommandLine();
	if (automationInit == EAutomationInit::Failed)
	{
		// --script was given but cannot run: never fall back to an interactive, focused game.
		return 2;
	}
	bool bScripted = automationInit == EAutomationInit::Scripted;
	// A scripted run must not steal focus from the user; with --hidden it is not shown at all.
	if (bScripted) nCmdShow = automation->IsHidden() ? SW_HIDE : SW_SHOWNOACTIVATE;
	// Game time is always the sum of the dt given to Update (see RunStep).
	FGameClock::EnableVirtualTime();

	// Draw at real pixels on high-DPI screens, and pick the integer scale from the system DPI.
	// System-aware (not per-monitor): on a monitor with another DPI Windows rescales the window.
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);
	UINT dpi = GetDpiForSystem();
	int viewScale = max(1, (int)(VIEW_SCALE * dpi / 96.0f + 0.5f));

	HWND hWnd = CreateGameWindow(hInstance, nCmdShow, SCREEN_WIDTH, SCREEN_HEIGHT);

	SetDebugWindow(hWnd);
	FRenderer::Get().Init(hWnd, hInstance);
	FRenderer::Get().SetFadeEnabled(!bScripted || automation->WantsFade());
	AHud::bMenuTint = !bScripted || automation->WantsOverlay();

	FInputSystem::Get().Init(hWnd, hInstance);
	FInputSystem::Get().InitKeyboard();

	// Only a normal interactive run uses the save game and Input.ini (scripts, recordings and replays
	// start from the defaults), unless --save-game or --input-ini names a file for a test.
	if (!automation->GetSaveGamePath().empty()) FSaveGame::Path = automation->GetSaveGamePath();
	bool bNormalRun = automationInit == EAutomationInit::NotRequested && !FInputRecorder::Get()->IsRecording() && !FStateLog::Get()->IsOpen();
	FSaveGame::bEnabled = bNormalRun || !automation->GetSaveGamePath().empty();
	FSaveGame::Load();
	LoadInputConfig(automation, bNormalRun);
	// Sound in interactive play (a recording is still interactive play); in automation runs only with --sound.
	bool bSound = automationInit == EAutomationInit::NotRequested ? !automation->IsMuted() : automation->WantsSound();
	if (bSound) FAudioSystem::Get().Init(L"Content/Audio");
	// Opens the start level: the save game and the key bindings are ready before it.
	UGameInstance::Get().Load(L"mario-sample.txt");

	// Size the window so its client area is exactly the view at VIEW_SCALE (sharp integer scaling).
	RECT windowRect = { 0, 0, VIEW_WIDTH * viewScale, VIEW_HEIGHT * viewScale };
	AdjustWindowRectExForDpi(&windowRect, GAME_WINDOW_STYLE, FALSE, 0, dpi);
	SetWindowPos(hWnd, 0, 0, 0, windowRect.right - windowRect.left, windowRect.bottom - windowRect.top, SWP_NOMOVE | SWP_NOOWNERZORDER | SWP_NOZORDER | (bScripted ? SWP_NOACTIVATE : 0));

	return 0;
}

void UGameEngine::Shutdown()
{
	FAudioSystem::Get().Shutdown();
	FAutomationDriver::Get()->Shutdown();
}

void UGameEngine::Render()
{

	ID3D10Device* pD3DDevice = FRenderer::Get().GetDirect3DDevice();
	IDXGISwapChain* pSwapChain = FRenderer::Get().GetSwapChain();
	ID3D10RenderTargetView* pRenderTargetView = FRenderer::Get().GetRenderTargetView();
	ID3DX10Sprite* spriteHandler = FRenderer::Get().GetSpriteHandler();

	pD3DDevice->ClearRenderTargetView(pRenderTargetView, BACKGROUND_COLOR);

	spriteHandler->Begin(D3DX10_SPRITE_SORT_TEXTURE);

	FLOAT NewBlendFactor[4] = { 0,0,0,0 };
	pD3DDevice->OMSetBlendState(FRenderer::Get().GetAlphaBlending(), NewBlendFactor, 0xffffffff);

	if (ULevel* Level = UGameInstance::Get().GetCurrentLevel()) Level->Render();	// none: the start level is missing (logged)
	FRenderer::Get().DrawFade();
	FDebugOverlay::Get()->Render();
	
	spriteHandler->End();
	FAutomationDriver::Get()->AfterRender();
	pSwapChain->Present(0, 0);
}

// One simulation step. Held keys (KeyState) are processed on every step, key events only on the
// first step of a rendered frame (they are recorded on that step, so a replay delivers them alike).
// Game time (FGameClock) advances with the world and stops while the game is paused.
void UGameEngine::RunStep(DWORD dt, bool bProcessInput, DWORD frameMs)
{
	// Paused is read before input: the step in which the pause key is pressed still advances the
	// clock once (the world is already skipped in that step). Harmless, and keeps scripts identical.
	if (UGameInstance::Get().GetIsPauseGame() != 1) FGameClock::Advance(dt);
	FInputRecorder::Get()->BeginFrame(dt);
	FAutomationDriver::Get()->BeginFrame();
	FDebugOverlay::Get()->OnFrame(dt, frameMs);
	// Held keys every step, key events on the first step of the frame only.
	FInputSystem::Get().ProcessKeyboard(bProcessInput);
	FInputRecorder::Get()->EndFrame();
	if (ULevel* Level = UGameInstance::Get().GetCurrentLevel()) Level->Update(dt);
	FStateLog::Get()->WriteFrame();
}

// Milliseconds from the high-resolution counter (GetTickCount64 only ticks every ~15.6 ms).
static double NowMsPrecise()
{
	static LARGE_INTEGER frequency = []() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return f; }();
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return (double)counter.QuadPart * 1000.0 / (double)frequency.QuadPart;
}

int UGameEngine::Run()
{
	// 1 ms timer resolution so Sleep(1) really sleeps ~1 ms while waiting for the next step.
	timeBeginPeriod(1);
	MSG msg;
	int done = 0;
	double lastTime = NowMsPrecise();
	double accumulator = 0;
	FAutomationDriver* automation = FAutomationDriver::Get();
	bool bScripted = automation->IsActive();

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
			UGameInstance::Get().SwitchScene();
			continue;
		}

		// Real time, or simulated frame lengths when a script tests this loop (--frame-ms).
		double now = bScripted ? lastTime + automation->GetSimulatedFrameMs() : NowMsPrecise();
		DWORD frameMs = (DWORD)(now - lastTime + 0.5);
		accumulator += now - lastTime;
		lastTime = now;
		if (accumulator > FixedStepMs * MaxStepsPerFrame) accumulator = FixedStepMs * MaxStepsPerFrame;

		if (accumulator < FixedStepMs)
		{
			Sleep(1);
			continue;
		}

		bool bFirstStep = true;
		while (accumulator >= FixedStepMs)
		{
			RunStep(FixedStepMs, bFirstStep, frameMs);
			bFirstStep = false;
			accumulator -= FixedStepMs;
			// A scene switch takes effect after the frame; do not keep simulating the old scene.
			if (UGameInstance::Get().IsSceneSwitchPending()) { accumulator = 0; break; }
		}
		Render();
		UGameInstance::Get().SwitchScene();
	}

	timeEndPeriod(1);
	return 1;
}

