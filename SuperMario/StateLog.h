#pragma once

#include <windows.h>
#include <cstdio>
#include <string>

/*
	FStateLog - writes the game state of every frame to a file (--statelog <file>).

	One line per frame, after Update:
		<frame> s=<scene> p=<x>,<y> v=<vx>,<vy> st=<state> lv=<level> g=<onGround> c=<camX>,<camY>
		n=<objects> life=<lives> coin=<coins> pt=<points> h=<hash>
	h is an FNV-1a hash of everything before it plus the hash of the previous frame, so the first
	differing frame between two logs is where the hashes start to differ.
	Tools/Automation/run_tests.py compares these logs against the golden ones.
*/
class FStateLog
{
public:
	static FStateLog* Get();

	bool Open(const std::wstring& Path);
	void Close();
	void WriteFrame();

private:
	FStateLog() = default;

	FILE* File = nullptr;
	int Frame = 0;
	unsigned int PreviousHash = 2166136261u;
};
