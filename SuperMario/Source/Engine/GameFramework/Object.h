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

	// True once the object is going away (an actor after Destroy(), a component of such an actor).
	// Callbacks owned by such an object (timers) are not run any more.
	virtual bool IsPendingKill() const { return Outer != nullptr && Outer->IsPendingKill(); }

protected:
	friend class UWorld;
	friend class AActor;

	std::string Name;
	UObject* Outer = nullptr;
};
