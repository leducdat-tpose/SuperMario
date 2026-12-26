#pragma once

/*
	FDebugIds - one creation counter shared by legacy objects and actors, for regression logs.
	A class moved from the legacy code to an actor and created in the same order keeps its ids, so
	state logs stay comparable across the move.
*/
class FDebugIds
{
public:
	static int Next() { return ++Counter(); }
	// The last id handed out (0 before the first).
	static int Last() { return Counter(); }

	// Order keys merge the legacy object list and the world's actors into one sequence (collision
	// targets, drawing) in the order the legacy list would have had: an actor sorts by its creation
	// id, a legacy object by the moment it was added to the list (after every id handed out so far).
	static int ActorOrderKey(int DebugId) { return 2 * DebugId; }
	static int ListOrderKeyNow() { return 2 * Last() + 1; }

private:
	static int& Counter() { static int Value = 0; return Value; }
};
