#pragma once

#include <string>

/*
	FSaveGame - the player's progress in Saved/SaveGame.json: world, coins, lives, points, the
	cards, the finished levels (by level id). Saved when the world map opens, loaded at start-up.

	Off for automation, replays, recordings and state logs (bEnabled), so regression runs always
	start from the default data and a recording replays from the same start.
*/
class FSaveGame
{
public:
	static bool bEnabled;
	static std::wstring Path;	// ../Saved/SaveGame.json unless --save-game names another
	static const std::wstring& GetPath() { return Path; }

	// The current progress (UPlatformerGameInstance) to the save file; false if it cannot be written.
	static bool Save();
	// The save file into UPlatformerGameInstance; false if there is none or it is not valid (nothing changes;
	// an invalid file also turns saving off for this run, so it is kept as it is).
	static bool Load();

private:
	static bool Reject(const wchar_t* Reason);
};
