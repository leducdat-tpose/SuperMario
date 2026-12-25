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

#include <cstdio>
#include <cwchar>
#include <shellapi.h>

#include "GameEngine.h"
#include "EngineTests.h"
#include "GameTests.h"

// --selftest [--log <file>]: run the engine self-tests without a window; exit code 0 when they pass.
static bool RunSelfTestIfRequested(int& OutExitCode)
{
	int argc = 0;
	LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	bool bSelfTest = false;
	const wchar_t* logPath = L"../Saved/Automation/selftest.log";
	for (int i = 1; argv != nullptr && i < argc; i++)
	{
		if (wcscmp(argv[i], L"--selftest") == 0) bSelfTest = true;
		else if (wcscmp(argv[i], L"--log") == 0 && i + 1 < argc) logPath = argv[++i];
	}
	if (bSelfTest)
	{
		CreateDirectoryW(L"../Saved", nullptr);
		CreateDirectoryW(L"../Saved/Automation", nullptr);
		FILE* out = nullptr;
		if (_wfopen_s(&out, logPath, L"w") != 0) out = nullptr;
		FILE* target = out != nullptr ? out : stderr;
		OutExitCode = RunEngineTests(target);
		if (RunCollisionParityTests(target, 20000) != 0) OutExitCode = 1;
		if (out != nullptr) fclose(out);
	}
	if (argv != nullptr) LocalFree(argv);
	return bSelfTest;
}

int WINAPI WinMain(
	_In_ HINSTANCE hInstance,
	_In_opt_ HINSTANCE hPrevInstance,
	_In_ LPSTR lpCmdLine,
	_In_ int nCmdShow
) {
	int selfTestResult = 0;
	if (RunSelfTestIfRequested(selfTestResult)) return selfTestResult;

	UGameEngine engine;
	int initResult = engine.Init(hInstance, nCmdShow);
	if (initResult == 0) engine.Run();
	engine.Shutdown();
	return initResult;
}
