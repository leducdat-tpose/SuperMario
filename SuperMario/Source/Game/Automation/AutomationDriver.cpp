#include "AutomationDriver.h"

#include <cstdarg>
#include <cmath>
#include <typeinfo>
#include <fstream>
#include <sstream>
#include <shellapi.h>

#include "Game.h"
#include "PlayScene.h"
#include "Mario.h"
#include "DataManager.h"
#include "InputRecorder.h"
#include "StateLog.h"
#include "DebugOverlay.h"
#include "AutomationProbe.h"
#include "TestRunner.h"
#include "Log.h"
#include "Coverage.h"
#include "World.h"

FAutomationDriver* FAutomationDriver::Instance = nullptr;

FAutomationDriver* FAutomationDriver::Get()
{
	if (Instance == nullptr) Instance = new FAutomationDriver();
	return Instance;
}

static std::string ToNarrow(const std::wstring& Wide)
{
	if (Wide.empty()) return std::string();
	int Size = WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), (int)Wide.size(), nullptr, 0, nullptr, nullptr);
	std::string Result(Size, '\0');
	WideCharToMultiByte(CP_UTF8, 0, Wide.c_str(), (int)Wide.size(), &Result[0], Size, nullptr, nullptr);
	return Result;
}

static std::wstring ToWide(const std::string& Narrow)
{
	if (Narrow.empty()) return std::wstring();
	int Size = MultiByteToWideChar(CP_UTF8, 0, Narrow.c_str(), (int)Narrow.size(), nullptr, 0);
	std::wstring Result(Size, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, Narrow.c_str(), (int)Narrow.size(), &Result[0], Size);
	return Result;
}

// Creates every missing directory on the way to a file path.
static void EnsureParentDirectory(const std::wstring& FilePath)
{
	for (size_t i = 0; i < FilePath.size(); i++)
	{
		if (FilePath[i] == L'/' || FilePath[i] == L'\\')
		{
			std::wstring Dir = FilePath.substr(0, i);
			if (!Dir.empty() && Dir.back() != L':') CreateDirectoryW(Dir.c_str(), nullptr);
		}
	}
}

EAutomationInit FAutomationDriver::InitFromCommandLine()
{
	int Argc = 0;
	LPWSTR* Argv = CommandLineToArgvW(GetCommandLineW(), &Argc);
	if (Argv == nullptr) return EAutomationInit::NotRequested;

	std::wstring ScriptPath, ReplayPath, RecordPath, StateLogPath;
	bool bFullStateLog = false;
	std::wstring LogPath = L"../Saved/Automation/automation.log";
	for (int i = 1; i < Argc; i++)
	{
		std::wstring Arg = Argv[i];
		if (Arg == L"--script" && i + 1 < Argc) ScriptPath = Argv[++i];
		else if (Arg == L"--replay" && i + 1 < Argc) ReplayPath = Argv[++i];
		else if (Arg == L"--record" && i + 1 < Argc) RecordPath = Argv[++i];
		else if (Arg == L"--statelog" && i + 1 < Argc) StateLogPath = Argv[++i];
		else if (Arg == L"--statelog-full" && i + 1 < Argc) { StateLogPath = Argv[++i]; bFullStateLog = true; }
		else if (Arg == L"--log" && i + 1 < Argc) LogPath = Argv[++i];
		else if (Arg == L"--frame-ms" && i + 1 < Argc) SimulatedFrameMs = (DWORD)_wtoi(Argv[++i]);
		else if (Arg == L"--hidden") bHidden = true;
	}
	LocalFree(Argv);

	// Recording and state logging work in every mode, including interactive play.
	if (!RecordPath.empty())
	{
		EnsureParentDirectory(RecordPath);
		if (!FInputRecorder::Get()->Open(RecordPath)) return EAutomationInit::Failed;
	}
	if (!StateLogPath.empty())
	{
		EnsureParentDirectory(StateLogPath);
		if (!FStateLog::Get()->Open(StateLogPath, bFullStateLog)) return EAutomationInit::Failed;
	}

	if (ScriptPath.empty() && ReplayPath.empty()) return EAutomationInit::NotRequested;
	if (!ScriptPath.empty() && !ReplayPath.empty()) return EAutomationInit::Failed;

	EnsureParentDirectory(LogPath);
	if (_wfopen_s(&LogFile, LogPath.c_str(), L"w") != 0)
	{
		LogFile = nullptr;
		OutputDebugStringW((L"[ERROR] cannot open automation log " + LogPath + L"\n").c_str());
	}

	if (!ReplayPath.empty())
	{
		std::string Error;
		if (!LoadReplayFile(ReplayPath, ReplayFrames, Error))
		{
			Log("[ERROR] replay %s: %s", ToNarrow(ReplayPath).c_str(), Error.c_str());
			return EAutomationInit::Failed;
		}
		bActive = true;
		bReplay = true;
		FLog::SetSink([](const char* Line) { FAutomationDriver::Get()->Log("%s", Line); });
		Log("[INFO] replay %s loaded, %d frames", ToNarrow(ReplayPath).c_str(), (int)ReplayFrames.size());
		return EAutomationInit::Scripted;
	}

	if (!LoadScript(ScriptPath))
	{
		Log("[ERROR] cannot open script %s", ToNarrow(ScriptPath).c_str());
		return EAutomationInit::Failed;
	}

	bActive = true;
	FLog::SetSink([](const char* Line) { FAutomationDriver::Get()->Log("%s", Line); });
	Log("[INFO] script %s loaded, %d commands, fixed frame %u ms, frames numbered from 1",
		ToNarrow(ScriptPath).c_str(), (int)Commands.size(), (unsigned)FixedFrameMs);
	return EAutomationInit::Scripted;
}

DWORD FAutomationDriver::GetNextFrameDt() const
{
	if (bReplay && NextReplayFrame < ReplayFrames.size()) return ReplayFrames[NextReplayFrame].Dt;
	return FixedFrameMs;
}

void FAutomationDriver::BeginReplayFrame()
{
	if (NextReplayFrame >= ReplayFrames.size())
	{
		Finish("end of replay");
		return;
	}
	const FReplayFrame& Replay = ReplayFrames[NextReplayFrame++];
	memset(KeyStates, 0, sizeof(KeyStates));
	for (int Key : Replay.DownKeys)
	{
		if (Key >= 0 && Key < 256) KeyStates[Key] = 0x80;
	}
	FrameEvents = Replay.Events;
	bHasFrameEvents = true;
	bNoInputFrame = Replay.bNoInput;
	for (const std::vector<std::string>& Action : Replay.Actions)
	{
		FCommand Command;
		Command.Name = Action[0];
		Command.Args.assign(Action.begin() + 1, Action.end());
		FInputRecorder::Get()->AddAction(Command.Name, Command.Args);	// re-recording keeps them
		ExecuteAction(Command);
	}
	// The last recorded frame still runs; the game exits right after it, like "quit" in a script.
	if (NextReplayFrame >= ReplayFrames.size()) Finish("end of replay");
}

void FAutomationDriver::Shutdown()
{
	FInputRecorder::Get()->Close();
	FStateLog::Get()->Close();
	if (LogFile != nullptr)
	{
		fclose(LogFile);
		LogFile = nullptr;
	}
	delete Instance;
	Instance = nullptr;
}

void FAutomationDriver::Finish(const char* Reason)
{
	if (bFinished) return;
	bFinished = true;
	Log("[INFO] %s at frame %d", Reason, Frame);
	ReportCoverage();
	PostQuitMessage(0);
}

void FAutomationDriver::CancelPendingRelease(int Key)
{
	for (size_t i = 0; i < PendingReleases.size();)
	{
		if (PendingReleases[i].first == Key) PendingReleases.erase(PendingReleases.begin() + i);
		else i++;
	}
}

bool FAutomationDriver::LoadScript(const std::wstring& Path)
{
	std::ifstream File(Path);
	if (!File.is_open()) return false;

	std::string Line;
	int LineNumber = 0;
	while (std::getline(File, Line))
	{
		LineNumber++;
		size_t Comment = Line.find('#');
		if (Comment != std::string::npos) Line = Line.substr(0, Comment);

		std::istringstream Stream(Line);
		FCommand Command;
		if (!(Stream >> Command.Name)) continue;
		std::string Arg;
		while (Stream >> Arg) Command.Args.push_back(Arg);
		Command.Line = LineNumber;
		Commands.push_back(Command);
	}
	return true;
}

void FAutomationDriver::BeginFrame()
{
	bHasFrameEvents = false;
	bNoInputFrame = false;
	FrameEvents.clear();
	if (!bActive || bFinished) return;
	Frame++;

	if (bReplay)
	{
		BeginReplayFrame();
		return;
	}

	// Releases scheduled by "hold"
	for (size_t i = 0; i < PendingReleases.size();)
	{
		if (--PendingReleases[i].second <= 0)
		{
			KeyStates[PendingReleases[i].first] = 0;
			PendingReleases.erase(PendingReleases.begin() + i);
		}
		else i++;
	}

	if (WaitFrames > 0)
	{
		WaitFrames--;
		if (WaitFrames > 0) return;
	}

	// "wait_until": hold the commands until the condition holds (checked at the start of the frame,
	// before this frame's update) or the timeout runs out, which fails the run.
	if (bWaitingUntil)
	{
		if (EvaluateCondition(WaitUntilCommand))
		{
			bWaitingUntil = false;
		}
		else if (--WaitUntilFramesLeft <= 0)
		{
			bWaitingUntil = false;
			Log("[ERROR] line %d: wait_until timed out at frame %d", WaitUntilCommand.Line, Frame);
		}
		else return;
	}

	while (NextCommand < Commands.size() && WaitFrames == 0 && !bWaitingUntil)
	{
		Execute(Commands[NextCommand++]);
	}

	// Input stays injected (bActive) until the process exits; the physical keyboard never takes over.
	if (NextCommand >= Commands.size() && WaitFrames == 0 && PendingReleases.empty())
	{
		Finish("end of script");
	}
}

void FAutomationDriver::Execute(const FCommand& Command)
{
	auto Arg = [&](size_t Index) -> std::string { return Index < Command.Args.size() ? Command.Args[Index] : std::string(); };

	if (Command.Name == "wait")
	{
		// Commands after "wait N" run N frames later.
		WaitFrames = max(0, atoi(Arg(0).c_str()));
	}
	else if (Command.Name == "press" || Command.Name == "release" || Command.Name == "hold")
	{
		int Key = ParseKey(Arg(0));
		if (Key < 0)
		{
			Log("[ERROR] line %d: unknown key '%s'", Command.Line, Arg(0).c_str());
			return;
		}
		// A later command on the same key overrides an earlier hold.
		CancelPendingRelease(Key);
		if (Command.Name == "release") KeyStates[Key] = 0;
		else KeyStates[Key] = 0x80;
		if (Command.Name == "hold") PendingReleases.push_back({ Key, max(1, atoi(Arg(1).c_str())) });
	}
	else if (Command.Name == "shot")
	{
		PendingShots.push_back(Arg(0));
		// The shot shows this frame as the commands before it left it: the commands after it run
		// from the next frame on (otherwise "shot" followed by "hold W" captured the unpaused game).
		WaitFrames = 1;
	}
	else if (Command.Name == "state")
	{
		LogState(Arg(0));
	}
	else if (IsAction(Command.Name))
	{
		FInputRecorder::Get()->AddAction(Command.Name, Command.Args);
		ExecuteAction(Command);
	}
	else if (Command.Name == "wait_until")
	{
		WaitUntilCommand = Command;
		WaitUntilFramesLeft = max(1, atoi(Command.Args.empty() ? "1" : Command.Args.back().c_str()));
		bWaitingUntil = !EvaluateCondition(Command);
	}
	else if (Command.Name == "expect_coverage")
	{
		for (const std::string& Name : Command.Args) ExpectedCoverage.push_back(Name);
	}
	else if (Command.Name == "objects")
	{
		LogObjects(Arg(0).empty() ? 200.0f : (float)atof(Arg(0).c_str()));
	}
	else if (Command.Name == "quit")
	{
		NextCommand = Commands.size();
		Finish("quit");
	}
	else
	{
		Log("[ERROR] line %d: unknown command '%s'", Command.Line, Command.Name.c_str());
	}
}

bool FAutomationDriver::IsAction(const std::string& Name)
{
	return Name == "teleport" || Name == "kill" || Name == "setlevel" || Name == "bbox" || Name == "overlay"
		|| Name == "spawnprobe" || Name == "spawnrunner" || Name == "place";
}

// Type name as the state log writes it: no "class " and no C/A prefix ("CKoopas" -> "Koopas").
static std::string CleanTypeName(const char* Raw)
{
	std::string Name = Raw;
	if (Name.rfind("class ", 0) == 0) Name = Name.substr(6);
	if (Name.size() > 1 && (Name[0] == 'C' || Name[0] == 'A') && isupper((unsigned char)Name[1])) Name = Name.substr(1);
	return Name;
}

// One view over the scene's legacy objects and the world's actors, for the commands that look
// things up by id or type (a class moved to an actor stays reachable under the same id and name).
struct FSceneEntity
{
	int Id = 0;
	std::string Type;
	float X = 0, Y = 0;
	int State = 0;
	bool bEnable = true;
	bool bDeleted = false;
	CGameObject* Object = nullptr;
	AActor* Actor = nullptr;
};

static std::vector<FSceneEntity> GatherEntities(CPlayScene* Scene)
{
	std::vector<FSceneEntity> Out;
	if (Scene == nullptr) return Out;
	for (LPGAMEOBJECT Obj : Scene->GetObjects())
	{
		FSceneEntity E;
		E.Id = Obj->GetDebugId();
		E.Type = CleanTypeName(typeid(*Obj).name());
		Obj->GetPosition(E.X, E.Y);
		E.State = Obj->GetState();
		E.bEnable = Obj->IsEnable();
		E.bDeleted = Obj->IsDeleted();
		E.Object = Obj;
		Out.push_back(E);
	}
	if (UWorld* World = Scene->GetWorld())
	{
		World->ForEachActor([&Out](AActor* Actor)
		{
			FSceneEntity E;
			E.Id = Actor->GetDebugId();
			E.Type = CleanTypeName(typeid(*Actor).name());
			FVector2D Location = Actor->GetActorLocation();
			E.X = Location.X;
			E.Y = Location.Y;
			E.State = Actor->GetDebugState();
			E.bEnable = Actor->IsDebugEnabled();
			E.Actor = Actor;
			Out.push_back(E);
		});
	}
	return Out;
}

bool FAutomationDriver::EvaluateCondition(const FCommand& Command)
{
	auto Arg = [&](size_t Index) -> std::string { return Index < Command.Args.size() ? Command.Args[Index] : std::string(); };
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	const std::string& What = Arg(0);

	if (What == "scene") return Scene != nullptr && Scene->GetId() == atoi(Arg(1).c_str());
	if (Scene == nullptr) return false;
	AMario* Mario = Scene->GetMario();
	if (What == "level") return Mario != nullptr && Mario->GetLevel() == atoi(Arg(1).c_str());
	if (What == "onground") return Mario != nullptr && Mario->IsOnPlatform();
	if (What == "near")
	{
		// near <Type> <x> <tolerance> <timeout>: an object of that type within tolerance of x
		float X = (float)atof(Arg(2).c_str()), Tolerance = (float)atof(Arg(3).c_str());
		for (const FSceneEntity& E : GatherEntities(Scene))
		{
			if (!E.bDeleted && _stricmp(E.Type.c_str(), Arg(1).c_str()) == 0 && fabsf(E.X - X) <= Tolerance) return true;
		}
		return false;
	}
	if (What == "state")
	{
		// state <Type> <state> <timeout>: an object of that type in that state
		int State = atoi(Arg(2).c_str());
		for (const FSceneEntity& E : GatherEntities(Scene))
		{
			if (!E.bDeleted && _stricmp(E.Type.c_str(), Arg(1).c_str()) == 0 && E.State == State) return true;
		}
		return false;
	}
	Log("[ERROR] line %d: unknown wait_until condition '%s'", Command.Line, What.c_str());
	return true;
}

// Commands that change the game directly instead of through input. They work in Release builds
// (unlike the debug keys) and are recorded into replays.
void FAutomationDriver::ExecuteAction(const FCommand& Command)
{
	auto Arg = [&](size_t Index) -> std::string { return Index < Command.Args.size() ? Command.Args[Index] : std::string(); };
	CGame* Game = CGame::GetInstance();
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(Game->GetCurrentScene());
	AMario* Mario = Scene != nullptr ? Scene->GetMario() : nullptr;

	if (Command.Name == "bbox" || Command.Name == "overlay")
	{
		bool bOn = Arg(0) != "off";
		if (Command.Name == "bbox")
		{
			if ((Game->GetIsDisplayBoundingBox() == 1) != bOn) Game->OnOffDisplayBoundingBox();
		}
		else if (FDebugOverlay::Get()->IsVisible() != bOn) FDebugOverlay::Get()->Toggle();
		return;
	}

	if (Command.Name == "place")
	{
		// place <id> <x> <y> [vx vy]: move an object or actor (by the id the state log shows) - test setup
		int Id = atoi(Arg(0).c_str());
		const FSceneEntity* Found = nullptr;
		std::vector<FSceneEntity> Entities = GatherEntities(Scene);
		for (const FSceneEntity& E : Entities)
		{
			if (E.Id == Id) { Found = &E; break; }
		}
		if (Found == nullptr)
		{
			Log("[ERROR] frame %d: place: no object with id %d", Frame, Id);
			return;
		}
		float X = (float)atof(Arg(1).c_str()), Y = (float)atof(Arg(2).c_str());
		float Vx = (float)atof(Arg(3).c_str()), Vy = (float)atof(Arg(4).c_str());
		if (Found->Object != nullptr)
		{
			Found->Object->SetPosition(X, Y);
			Found->Object->SetSpeed(Vx, Vy);
		}
		else
		{
			Found->Actor->SetActorLocation(FVector2D(X, Y));
			Found->Actor->SetDebugVelocity(FVector2D(Vx, Vy));
		}
		Log("[INFO] frame %d place %d at %s,%s", Frame, Id, Arg(1).c_str(), Arg(2).c_str());
		return;
	}
	if (Command.Name == "spawnrunner")
	{
		UWorld* World = Scene != nullptr ? Scene->GetWorld() : nullptr;
		if (World == nullptr)
		{
			Log("[ERROR] frame %d: spawnrunner needs a play scene", Frame);
			return;
		}
		ATestRunner* Runner = World->SpawnActor<ATestRunner>(FVector2D((float)atof(Arg(0).c_str()), (float)atof(Arg(1).c_str())));
		Runner->SetName("runner");
		if (!Arg(2).empty()) Runner->Direction = (float)atof(Arg(2).c_str());
		Log("[INFO] frame %d spawnrunner %s %s %s", Frame, Arg(0).c_str(), Arg(1).c_str(), Arg(2).c_str());
		return;
	}
	if (Command.Name == "spawnprobe")
	{
		UWorld* World = Scene != nullptr ? Scene->GetWorld() : nullptr;
		if (World == nullptr)
		{
			Log("[ERROR] frame %d: spawnprobe needs a play scene", Frame);
			return;
		}
		AAutomationProbe* Probe = World->SpawnActor<AAutomationProbe>(FVector2D((float)atof(Arg(0).c_str()), (float)atof(Arg(1).c_str())));
		Probe->SetName("probe");
		if (!Arg(2).empty()) Probe->LifetimeMs = (float)atof(Arg(2).c_str());
		Log("[INFO] frame %d spawnprobe %s %s %s", Frame, Arg(0).c_str(), Arg(1).c_str(), Arg(2).c_str());
		return;
	}

	if (Mario == nullptr)
	{
		Log("[ERROR] frame %d: %s needs a player", Frame, Command.Name.c_str());
		return;
	}
	if (Command.Name == "teleport")
	{
		Mario->SetPlayerPosition((float)atof(Arg(0).c_str()), (float)atof(Arg(1).c_str()));
		Mario->SetDebugVelocity(FVector2D((float)atof(Arg(2).c_str()), (float)atof(Arg(3).c_str())));
	}
	else if (Command.Name == "kill") Mario->SetState(MARIO_STATE_DIE);
	else if (Command.Name == "setlevel") Mario->SetLevel(atoi(Arg(0).c_str()));
	Log("[INFO] frame %d %s %s %s", Frame, Command.Name.c_str(), Arg(0).c_str(), Arg(1).c_str());
}

void FAutomationDriver::AfterRender()
{
	if (PendingShots.empty()) return;
	for (const std::string& Path : PendingShots) SaveBackBuffer(Path);
	PendingShots.clear();
}

void FAutomationDriver::SaveBackBuffer(const std::string& Path)
{
	CGame* Game = CGame::GetInstance();
	ID3D10Texture2D* BackBuffer = nullptr;
	HRESULT Hr = Game->GetSwapChain()->GetBuffer(0, __uuidof(ID3D10Texture2D), (LPVOID*)&BackBuffer);
	if (FAILED(Hr) || BackBuffer == nullptr)
	{
		Log("[ERROR] frame %d: cannot get back buffer", Frame);
		return;
	}

	// The game clears with alpha 0 and blending keeps alpha low, so copy to a staging texture and
	// force alpha to opaque; otherwise the PNG comes out fully transparent.
	D3D10_TEXTURE2D_DESC Desc;
	BackBuffer->GetDesc(&Desc);
	if (Desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM || Desc.SampleDesc.Count != 1)
	{
		BackBuffer->Release();
		Log("[ERROR] frame %d: unsupported back buffer (format %d, samples %u)", Frame, (int)Desc.Format, Desc.SampleDesc.Count);
		return;
	}
	Desc.Usage = D3D10_USAGE_STAGING;
	Desc.BindFlags = 0;
	Desc.CPUAccessFlags = D3D10_CPU_ACCESS_READ | D3D10_CPU_ACCESS_WRITE;
	Desc.MiscFlags = 0;

	ID3D10Device* Device = Game->GetDirect3DDevice();
	ID3D10Texture2D* Staging = nullptr;
	Hr = Device->CreateTexture2D(&Desc, nullptr, &Staging);
	if (FAILED(Hr))
	{
		BackBuffer->Release();
		Log("[ERROR] frame %d: cannot create staging texture (0x%08X)", Frame, (unsigned)Hr);
		return;
	}
	Device->CopyResource(Staging, BackBuffer);
	BackBuffer->Release();

	D3D10_MAPPED_TEXTURE2D Mapped;
	if (SUCCEEDED(Staging->Map(0, D3D10_MAP_READ_WRITE, 0, &Mapped)))
	{
		for (UINT Row = 0; Row < Desc.Height; Row++)
		{
			BYTE* Pixel = (BYTE*)Mapped.pData + Row * Mapped.RowPitch;
			for (UINT Col = 0; Col < Desc.Width; Col++) Pixel[Col * 4 + 3] = 0xFF; // R8G8B8A8
		}
		Staging->Unmap(0);
	}

	std::wstring WidePath = ToWide(Path);
	EnsureParentDirectory(WidePath);
	Hr = D3DX10SaveTextureToFileW(Staging, D3DX10_IFF_PNG, WidePath.c_str());
	Staging->Release();

	if (FAILED(Hr)) Log("[ERROR] frame %d: saving %s failed (0x%08X)", Frame, Path.c_str(), (unsigned)Hr);
	else Log("[SHOT] frame %d -> %s", Frame, Path.c_str());
}

void FAutomationDriver::LogState(const std::string& Label)
{
	CGame* Game = CGame::GetInstance();
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(Game->GetCurrentScene());
	if (Scene == nullptr)
	{
		Log("[STATE] frame %d %s scene=? (not a play scene)", Frame, Label.c_str());
		return;
	}

	AMario* Mario = Scene->GetMario();
	float CamX = 0, CamY = 0;
	Game->GetCamPos(CamX, CamY);
	if (Mario == nullptr)
	{
		Log("[STATE] frame %d %s scene=%d player=none cam=(%.1f,%.1f)", Frame, Label.c_str(), Scene->GetId(), CamX, CamY);
		return;
	}

	FVector2D Location = Mario->GetActorLocation();
	FVector2D Speed = Mario->GetDebugVelocity();
	float X = Location.X, Y = Location.Y, Vx = Speed.X, Vy = Speed.Y;
	Log("[STATE] frame %d %s scene=%d pos=(%.1f,%.1f) vel=(%.3f,%.3f) state=%d level=%d onGround=%d life=%d paused=%d enable=%d cam=(%.1f,%.1f)",
		Frame, Label.c_str(), Scene->GetId(), X, Y, Vx, Vy, Mario->GetState(), Mario->GetLevel(),
		(int)Mario->IsOnPlatform(), CDataManager::getInstance()->getLifeIndex(), (int)(Game->GetIsPauseGame() == 1), (int)Mario->IsDebugEnabled(), CamX, CamY);
}

void FAutomationDriver::LogObjects(float Radius)
{
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(CGame::GetInstance()->GetCurrentScene());
	if (Scene == nullptr || Scene->GetMario() == nullptr) return;

	float Px, Py;
	Scene->GetMario()->GetPlayerPosition(Px, Py);
	for (const FSceneEntity& E : GatherEntities(Scene))
	{
		if (E.Actor == Scene->GetMario()) continue;
		if (fabsf(E.X - Px) > Radius || fabsf(E.Y - Py) > Radius) continue;
		// Static level geometry is noise here.
		if (E.Type == "Ground" || E.Type == "Platform" || E.Type == "Brick") continue;
		Log("[OBJ] frame %d %s id=%d pos=(%.1f,%.1f) state=%d enable=%d", Frame, E.Type.c_str(), E.Id, E.X, E.Y, E.State, (int)E.bEnable);
	}
}

void FAutomationDriver::ReportCoverage()
{
	for (const auto& Entry : FCoverage::All()) Log("[COVERAGE] %s %d", Entry.first.c_str(), Entry.second);
	for (const std::string& Name : ExpectedCoverage)
	{
		if (FCoverage::Get(Name) == 0) Log("[ERROR] expected code path %s never ran", Name.c_str());
	}
}

void FAutomationDriver::Log(const char* Fmt, ...)
{
	char Buffer[1024];
	va_list Args;
	va_start(Args, Fmt);
	vsnprintf(Buffer, sizeof(Buffer), Fmt, Args);
	va_end(Args);

	OutputDebugStringA(Buffer);
	OutputDebugStringA("\n");
	if (LogFile != nullptr)
	{
		fprintf(LogFile, "%s\n", Buffer);
		fflush(LogFile);
	}
}

int FAutomationDriver::ParseKey(const std::string& Name)
{
	struct FKeyName { const char* Name; int Code; };
	static const FKeyName Keys[] = {
		{ "LEFT", DIK_LEFT }, { "RIGHT", DIK_RIGHT }, { "UP", DIK_UP }, { "DOWN", DIK_DOWN },
		{ "A", DIK_A }, { "S", DIK_S }, { "W", DIK_W }, { "R", DIK_R }, { "P", DIK_P },
		{ "U", DIK_U }, { "T", DIK_T }, { "I", DIK_I }, { "O", DIK_O },
		{ "0", DIK_0 }, { "1", DIK_1 }, { "2", DIK_2 }, { "3", DIK_3 }, { "4", DIK_4 },
		{ "5", DIK_5 }, { "6", DIK_6 }, { "7", DIK_7 }, { "8", DIK_8 }, { "9", DIK_9 },
	};
	for (const FKeyName& Key : Keys)
	{
		if (_stricmp(Key.Name, Name.c_str()) == 0) return Key.Code;
	}
	if (_strnicmp(Name.c_str(), "dik:", 4) == 0)
	{
		int Code = atoi(Name.c_str() + 4);
		if (Code > 0 && Code < 256) return Code;
	}
	return -1;
}
