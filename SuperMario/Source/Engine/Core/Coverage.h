#pragma once

#include <map>
#include <string>

/*
	FCoverage - counts how often named code paths run, for regression scripts.

		COVERAGE("Mario.Goomba.Stomp");

	A script lists the paths it must exercise ("expect_coverage ..."); the automation log gets the
	table, and a path that never ran fails the run. Cheap enough to leave in.
*/
class FCoverage
{
public:
	static void Hit(const char* Name) { Counts()[Name]++; }
	static int Get(const std::string& Name)
	{
		auto It = Counts().find(Name);
		return It == Counts().end() ? 0 : It->second;
	}
	static const std::map<std::string, int>& All() { return Counts(); }

private:
	static std::map<std::string, int>& Counts() { static std::map<std::string, int> Map; return Map; }
};

#define COVERAGE(Name) FCoverage::Hit(Name)
