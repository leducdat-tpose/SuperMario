#pragma once
#include <string>
#include <iostream>
#include <vector>
#include <unordered_map>

#include "Delegate.h"
#include "debug.h"
#include "Level.h"

#define GADGET_NONE 0
#define GADGET_MUSHROOM 10
#define GADGET_FLOWER 20
#define GADGET_STAR 30

#define DEFAULT_LIFE 1
#define DEFAULT_COIN 0
#define DEFAULT_TIME 300
#define DEFAULT_POINT 0


class CDataManager
{
private:
	bool isInit;
	static CDataManager* instance;
	vector<int> gadgets;
	int id_world;
	int coin;
	int life;
	int point;
	int time;
	unordered_map<int, bool> finishStageOverWorld_1;

	CDataManager();
	~CDataManager()
	{
	}
public:
	// Broadcast after a change (the HUD listens): world, coins, lives or points; the cards.
	TMulticastDelegate<void()> OnProgressChanged;
	TMulticastDelegate<void()> OnCardsChanged;
	static CDataManager* getInstance()
	{
		if (instance == NULL)
		{
			DebugOut(L"[INFO]Creating DataManager.\n");
			instance = new CDataManager;
		}
		return instance;
	}

	static void Release()
	{
		if (instance != nullptr)
		{
			delete instance;
			instance = nullptr;
		}
	}

	void startInit()
	{
		if (isInit == true) return;
		isInit = true;
	}

	void Unload()
	{
		isInit = false;
	}

	void GetData(int& id_world, int& coin, int& life, int& point, vector<int>& gadgets);
	void SaveData(int coin, int life, int point, int time);
	void ResetData();
	void UpdateIdWorld(int id_world) { this->id_world = id_world; OnProgressChanged.Broadcast(); }
	void AddPoint(int point) { this->point += point; OnProgressChanged.Broadcast(); }
	void AddCoin(int coin) { this->coin += coin; OnProgressChanged.Broadcast(); }
	void AddLife(int life) { 
		this->life += life;
		if (this->life < 0)
		{
			UGameInstance::Get().SetIsGameOver(1);
			this->life = 0;
		}
		OnProgressChanged.Broadcast();
	}
	void UpdatePlayTime(int time) { this->time = time; }
	void UpdateGadget(int index);
	bool getIsFinishStage(int idScene)
	{
		return finishStageOverWorld_1[idScene];
	}
	int getLifeIndex() const
	{
		return this->life;
	}
	const unordered_map<int, bool>& GetFinishedStages() const { return finishStageOverWorld_1; }
	// From a save game (FSaveGame): replaces the progress.
	void LoadData(int InWorld, int InCoin, int InLife, int InPoint, const vector<int>& InGadgets, const vector<int>& InFinishedLevels)
	{
		id_world = InWorld;
		coin = InCoin;
		life = InLife;
		point = InPoint;
		gadgets = InGadgets;
		finishStageOverWorld_1.clear();
		finishStageOverWorld_1[1] = false;
		for (int Level : InFinishedLevels) finishStageOverWorld_1[Level] = true;
		OnProgressChanged.Broadcast();
		OnCardsChanged.Broadcast();
	}
	void SetIsFinishStage(int idScene, bool isFinish)
	{
		finishStageOverWorld_1[idScene] = isFinish;
	}
};
typedef CDataManager* LPDATAMANAGER;