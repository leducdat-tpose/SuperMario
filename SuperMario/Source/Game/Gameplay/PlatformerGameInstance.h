#pragma once

#include <unordered_map>
#include <vector>

#include "Delegate.h"
#include "GameInstance.h"

// The cards collected at the end of a level (three slots).
#define GADGET_NONE 0
#define GADGET_MUSHROOM 10
#define GADGET_FLOWER 20
#define GADGET_STAR 30

#define DEFAULT_LIFE 1
#define DEFAULT_COIN 0
#define DEFAULT_POINT 0

/*
	UPlatformerGameInstance - the game instance of this game: the player's progress across levels
	(world, coins, lives, points, the three cards, the finished levels; replaces the legacy
	CDataManager). Kept here and not in the level's game state because all of it carries from level
	to level, as before; FSaveGame saves and loads it. UGameInstance::Get() is this instance.
*/
class UPlatformerGameInstance : public UGameInstance
{
public:
	static UPlatformerGameInstance& Get();

	// Broadcast after a change (the HUD listens): world, coins, lives or points; the cards.
	TMulticastDelegate<void()> OnProgressChanged;
	TMulticastDelegate<void()> OnCardsChanged;

	int GetWorldId() const { return WorldId; }
	int GetCoins() const { return Coins; }
	int GetLives() const { return Lives; }
	int GetScore() const { return Score; }
	const std::vector<int>& GetCards() const { return Cards; }
	bool IsLevelFinished(int LevelId) const;
	const std::unordered_map<int, bool>& GetFinishedLevels() const { return FinishedLevels; }

	void AddScore(int Points);
	void AddCoins(int Count);
	// Below zero lives: game over (UGameInstance's flag), and the lives stay at 0.
	void AddLives(int Count);
	// Into the first empty slot (none: nothing happens).
	void AddCard(int Card);
	void SetLevelFinished(int LevelId, bool bFinished) { FinishedLevels[LevelId] = bFinished; }
	// A new game after game over: coins, lives, points and cards (not the world or finished levels).
	void ResetProgress();
	// From a save game (FSaveGame): replaces the progress.
	void LoadProgress(int InWorldId, int InCoins, int InLives, int InScore, const std::vector<int>& InCards, const std::vector<int>& InFinishedLevels);

private:
	UPlatformerGameInstance();

	int WorldId = 1;
	int Coins = DEFAULT_COIN;
	int Lives = DEFAULT_LIFE;
	int Score = DEFAULT_POINT;
	std::vector<int> Cards;
	std::unordered_map<int, bool> FinishedLevels;
};
