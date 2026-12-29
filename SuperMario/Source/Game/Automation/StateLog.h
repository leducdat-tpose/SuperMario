#pragma once

#include <windows.h>
#include <cstdio>
#include <string>

/*
	FStateLog - writes the game state of every frame to a file (--statelog <file>).

	One line per frame, after Update:
		<frame> s=<scene> p=<x>,<y> v=<vx>,<vy> st=<state> lv=<level> g=<onGround> c=<camX>,<camY>
		n=<objects> life=<lives> coin=<coins> pt=<points> w=<world hash> h=<hash>
	n counts the gameplay actors; w hashes them as one sorted list of entries (type name without
	the A prefix, position, speed, state, enable, deleted). o (after w) is a constant kept for the
	golden logs (it used to hash the legacy object list's update order).
	h is an FNV-1a hash of everything before it plus the hash of the previous frame, so the first
	differing frame between two logs is where the hashes start to differ.
	Tools/Automation/run_tests.py compares these logs against the golden ones.
*/
class FStateLog
{
public:
	static FStateLog* Get();

	// bFull also writes one "  o ..." line per object (for finding what differs).
	bool Open(const std::wstring& Path, bool bFull = false);
	void Close();
	void WriteFrame();
	bool IsOpen() const { return File != nullptr; }

private:
	FStateLog() = default;

	FILE* File = nullptr;
	bool bFullDump = false;
	int Frame = 0;
	unsigned int PreviousHash = 2166136261u;
};
