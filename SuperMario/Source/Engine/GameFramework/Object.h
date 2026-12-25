#pragma once

#include <string>

class UWorld;

/*
	UObject - base of engine objects that are not values (Unreal style, no reflection or GC).

	Ownership is explicit: actors are owned by their UWorld, components by their actor. Outer is the
	object this one belongs to (component -> actor -> world) and is how GetWorld() is found.
*/
class UObject
{
public:
	UObject() = default;
	virtual ~UObject() = default;

	UObject(const UObject&) = delete;
	UObject& operator=(const UObject&) = delete;

	const std::string& GetName() const { return Name; }
	void SetName(const std::string& InName) { Name = InName; }

	UObject* GetOuter() const { return Outer; }
	virtual UWorld* GetWorld() const { return Outer != nullptr ? Outer->GetWorld() : nullptr; }

protected:
	friend class UWorld;
	friend class AActor;

	std::string Name;
	UObject* Outer = nullptr;
};
