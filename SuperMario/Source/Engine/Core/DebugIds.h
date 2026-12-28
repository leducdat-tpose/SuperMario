#pragma once

/*
	FDebugIds - the creation counter of the gameplay actors, for regression logs (stable ids) and
	for the order key that decides update, collision target and draw order.
*/
class FDebugIds
{
public:
	static int Next() { return ++Counter(); }
	// The last id handed out (0 before the first).
	static int Last() { return Counter(); }

	// An actor sorts by its creation id (ActorOrderKey). OrderKeyAfterLastId is a key after
	// everything created so far, for an actor that must come later than it was created (where the
	// legacy code added an object to its list late: koopa, hidden button, static map tiles, menu arrow).
	static int ActorOrderKey(int DebugId) { return 2 * DebugId; }
	static int OrderKeyAfterLastId() { return 2 * Last() + 1; }

private:
	static int& Counter() { static int Value = 0; return Value; }
};
