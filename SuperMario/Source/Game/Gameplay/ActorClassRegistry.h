#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

class CPlayScene;

/*
	FActorClassRegistry - the object classes a scene file can name in its [OBJECTS] section
	("Goomba	320	384"): class name -> the function that spawns it at (X, Y) with the line's extra
	fields (Fields[3] onwards). Adding an object type to the data is one Register call.
*/
class FActorClassRegistry
{
public:
	using FSpawnFunction = std::function<void(CPlayScene& Scene, float X, float Y, const std::vector<std::string>& Fields)>;

	void Register(const std::string& ClassName, FSpawnFunction Spawn) { Classes[ClassName] = std::move(Spawn); }
	// The spawn function of ClassName, or nullptr.
	const FSpawnFunction* Find(const std::string& ClassName) const
	{
		auto It = Classes.find(ClassName);
		return It != Classes.end() ? &It->second : nullptr;
	}

private:
	std::map<std::string, FSpawnFunction> Classes;
};
