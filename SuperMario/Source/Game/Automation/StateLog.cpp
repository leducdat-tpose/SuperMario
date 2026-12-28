#include "StateLog.h"

#include "Game.h"
#include "PlayScene.h"
#include "Mario.h"
#include "DataManager.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <typeinfo>
#include <vector>

#include "World.h"

FStateLog* FStateLog::Get()
{
	static FStateLog Instance;
	return &Instance;
}

bool FStateLog::Open(const std::wstring& Path, bool bFull)
{
	Close();
	bFullDump = bFull;
	if (_wfopen_s(&File, Path.c_str(), L"w") != 0)
	{
		File = nullptr;
		return false;
	}
	Frame = 0;
	PreviousHash = 2166136261u;
	return true;
}

void FStateLog::Close()
{
	if (File != nullptr)
	{
		fclose(File);
		File = nullptr;
	}
}

static unsigned int Fnv1a(const char* Text, unsigned int Seed)
{
	unsigned int Hash = Seed;
	for (const char* C = Text; *C; C++)
	{
		Hash ^= (unsigned char)*C;
		Hash *= 16777619u;
	}
	return Hash;
}

void FStateLog::WriteFrame()
{
	if (File == nullptr) return;
	Frame++;

	CGame* Game = CGame::GetInstance();
	CPlayScene* Scene = dynamic_cast<CPlayScene*>(Game->GetCurrentScene());
	float CamX = 0, CamY = 0;
	Game->GetCamPos(CamX, CamY);

	int World = 0, Coin = 0, Life = 0, Point = 0;
	vector<int> Gadgets;
	CDataManager::getInstance()->GetData(World, Coin, Life, Point, Gadgets);

	// Every legacy object and every actor as one kind of entry: a stable id (creation order), the type
	// name without its C/A prefix (a class moved from CCoin to ACoin keeps the name "Coin"), position,
	// speed, state, enable, deleted. Entries are sorted by id, so moving a class from the legacy list
	// to the world does not change w when its behaviour does not change; o hashes the update order
	// of the legacy list, so order changes stay visible.
	std::vector<std::string> Entries;
	unsigned int OrderHash = 2166136261u;
	char Item[200];
	auto CleanName = [](const char* Raw) -> std::string
	{
		std::string Name = Raw;
		if (Name.rfind("class ", 0) == 0) Name = Name.substr(6);
		if (Name.size() > 1 && (Name[0] == 'C' || Name[0] == 'A') && isupper((unsigned char)Name[1])) Name = Name.substr(1);
		return Name;
	};
	if (Scene != nullptr)
	{
		for (LPGAMEOBJECT Obj : Scene->GetObjects())
		{
			float X, Y, Vx, Vy;
			Obj->GetPosition(X, Y);
			Obj->GetSpeed(Vx, Vy);
			sprintf_s(Item, "%08d %s %.3f %.3f %.4f %.4f %d %d %d;", Obj->GetDebugId(), CleanName(typeid(*Obj).name()).c_str(), X, Y, Vx, Vy,
				Obj->GetState(), (int)Obj->IsEnable(), (int)Obj->IsDeleted());
			Entries.push_back(Item);
			char Id[16];
			sprintf_s(Id, "%d;", Obj->GetDebugId());
			OrderHash = Fnv1a(Id, OrderHash);
		}
		if (UWorld* ActorWorld = Scene->GetWorld())
		{
			ActorWorld->ForEachActor([&](AActor* Actor)
			{
				FVector2D Location = Actor->GetActorLocation();
				FVector2D Velocity = Actor->GetDebugVelocity();
				sprintf_s(Item, "%08d %s %.3f %.3f %.4f %.4f %d %d %d;", Actor->GetDebugId(), CleanName(typeid(*Actor).name()).c_str(), Location.X, Location.Y,
					Velocity.X, Velocity.Y, Actor->GetDebugState(), (int)Actor->IsDebugEnabled(), 0);
				Entries.push_back(Item);
			});
		}
	}
	std::sort(Entries.begin(), Entries.end());
	unsigned int WorldHash = 2166136261u;
	for (const std::string& Entry : Entries)
	{
		WorldHash = Fnv1a(Entry.c_str(), WorldHash);
		if (bFullDump) fprintf(File, "  o %s\n", Entry.c_str());
	}

	char Line[512];
	AMario* Mario = Scene != nullptr ? Scene->GetMario() : nullptr;
	if (Mario != nullptr)
	{
		FVector2D Location = Mario->GetActorLocation();
		FVector2D Speed = Mario->GetDebugVelocity();
		float X = Location.X, Y = Location.Y, Vx = Speed.X, Vy = Speed.Y;
		sprintf_s(Line, "%d s=%d p=%.3f,%.3f v=%.4f,%.4f st=%d lv=%d g=%d c=%.2f,%.2f n=%d life=%d coin=%d pt=%d",
			Frame, Scene->GetId(), X, Y, Vx, Vy, Mario->GetState(), Mario->GetLevel(), (int)Mario->IsOnPlatform(),
			CamX, CamY, (int)Entries.size(), Life, Coin, Point);
	}
	else
	{
		sprintf_s(Line, "%d s=%d p=- c=%.2f,%.2f n=%d life=%d coin=%d pt=%d",
			Frame, Scene != nullptr ? Scene->GetId() : -1, CamX, CamY,
			(int)Entries.size(), Life, Coin, Point);
	}

	char Full[700];
	sprintf_s(Full, "%s w=%08x o=%08x", Line, WorldHash, OrderHash);
	PreviousHash = Fnv1a(Full, PreviousHash);
	fprintf(File, "%s h=%08x\n", Full, PreviousHash);
}
