#include "PlatformerGameInstance.h"

UPlatformerGameInstance& UPlatformerGameInstance::Get()
{
	static UPlatformerGameInstance Instance;
	return Instance;
}

UGameInstance& UGameInstance::Get()
{
	return UPlatformerGameInstance::Get();
}

UPlatformerGameInstance::UPlatformerGameInstance()
{
	ResetProgress();
}

bool UPlatformerGameInstance::IsLevelFinished(int LevelId) const
{
	auto It = FinishedLevels.find(LevelId);
	return It != FinishedLevels.end() && It->second;
}

void UPlatformerGameInstance::AddScore(int Points)
{
	Score += Points;
	OnProgressChanged.Broadcast();
}

void UPlatformerGameInstance::AddCoins(int Count)
{
	Coins += Count;
	OnProgressChanged.Broadcast();
}

void UPlatformerGameInstance::AddLives(int Count)
{
	Lives += Count;
	if (Lives < 0)
	{
		SetIsGameOver(1);
		Lives = 0;
	}
	OnProgressChanged.Broadcast();
}

void UPlatformerGameInstance::AddCard(int Card)
{
	for (int& Slot : Cards)
	{
		if (Slot == GADGET_NONE)
		{
			Slot = Card;
			OnCardsChanged.Broadcast();
			return;
		}
	}
}

void UPlatformerGameInstance::ResetProgress()
{
	Coins = DEFAULT_COIN;
	Lives = DEFAULT_LIFE;
	Score = DEFAULT_POINT;
	Cards.assign(3, GADGET_NONE);
	FinishedLevels[1] = false;	// as the legacy reset (level 1 is listed, not finished)
	OnProgressChanged.Broadcast();
	OnCardsChanged.Broadcast();
}

void UPlatformerGameInstance::LoadProgress(int InWorldId, int InCoins, int InLives, int InScore, const std::vector<int>& InCards, const std::vector<int>& InFinishedLevels)
{
	WorldId = InWorldId;
	Coins = InCoins;
	Lives = InLives;
	Score = InScore;
	Cards = InCards;
	FinishedLevels.clear();
	FinishedLevels[1] = false;
	for (int Level : InFinishedLevels) FinishedLevels[Level] = true;
	OnProgressChanged.Broadcast();
	OnCardsChanged.Broadcast();
}
