#include "StateLog.h"

#include "Game.h"
#include "PlayScene.h"
#include "Mario.h"
#include "DataManager.h"

#include <typeinfo>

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

	char Line[512];
	CMario* Mario = Scene != nullptr ? dynamic_cast<CMario*>(Scene->GetPlayer()) : nullptr;
	if (Mario != nullptr)
	{
		float X, Y, Vx, Vy;
		Mario->GetPosition(X, Y);
		static_cast<CGameObject*>(Mario)->GetSpeed(Vx, Vy);
		sprintf_s(Line, "%d s=%d p=%.3f,%.3f v=%.4f,%.4f st=%d lv=%d g=%d c=%.2f,%.2f n=%d life=%d coin=%d pt=%d",
			Frame, Scene->GetId(), X, Y, Vx, Vy, Mario->GetState(), Mario->GetLevel(), (int)Mario->GetIsOnPlatform(),
			CamX, CamY, (int)Scene->GetObjectCount(), Life, Coin, Point);
	}
	else
	{
		sprintf_s(Line, "%d s=%d p=- c=%.2f,%.2f n=%d life=%d coin=%d pt=%d",
			Frame, Scene != nullptr ? Scene->GetId() : -1, CamX, CamY,
			Scene != nullptr ? (int)Scene->GetObjectCount() : 0, Life, Coin, Point);
	}

	// Every object of the scene (type, position, state, enable) in one hash, so changes to enemies
	// and items are caught too, not only the player.
	unsigned int WorldHash = 2166136261u;
	if (Scene != nullptr)
	{
		char Item[160];
		for (LPGAMEOBJECT Obj : Scene->GetObjects())
		{
			float X, Y, Vx, Vy;
			Obj->GetPosition(X, Y);
			Obj->GetSpeed(Vx, Vy);
			sprintf_s(Item, "%s %.3f %.3f %.4f %.4f %d %d %d;", typeid(*Obj).name(), X, Y, Vx, Vy,
				Obj->GetState(), (int)Obj->IsEnable(), (int)Obj->IsDeleted());
			WorldHash = Fnv1a(Item, WorldHash);
			if (bFullDump) fprintf(File, "  o %s\n", Item);
		}
	}

	char Full[700];
	sprintf_s(Full, "%s w=%08x", Line, WorldHash);

	// Actors of the new framework, only when there are any (keeps older logs unchanged).
	UWorld* ActorWorld = Scene != nullptr ? Scene->GetWorld() : nullptr;
	if (ActorWorld != nullptr && ActorWorld->GetActorCount() > 0)
	{
		unsigned int ActorHash = 2166136261u;
		char Item[160];
		ActorWorld->ForEachActor([&](AActor* Actor)
		{
			FVector2D Location = Actor->GetActorLocation();
			sprintf_s(Item, "%s %s %.3f %.3f;", typeid(*Actor).name(), Actor->GetName().c_str(), Location.X, Location.Y);
			ActorHash = Fnv1a(Item, ActorHash);
			if (bFullDump) fprintf(File, "  o %s\n", Item);
		});
		size_t Used = strlen(Full);
		sprintf_s(Full + Used, sizeof(Full) - Used, " a=%d aw=%08x", (int)ActorWorld->GetActorCount(), ActorHash);
	}
	PreviousHash = Fnv1a(Full, PreviousHash);
	fprintf(File, "%s h=%08x\n", Full, PreviousHash);
}
