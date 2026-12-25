#pragma once

/*
	FDebugIds - one creation counter shared by legacy objects and actors, for regression logs.
	A class moved from the legacy code to an actor and created in the same order keeps its ids, so
	state logs stay comparable across the move.
*/
class FDebugIds
{
public:
	static int Next() { static int Counter = 1; return Counter++; }
};
