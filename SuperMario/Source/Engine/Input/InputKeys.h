#pragma once

#include <string>

/*
	FInputKeys - key names for config files and automation scripts, as DirectInput key codes:
	A-Z, 0-9, LEFT RIGHT UP DOWN, SPACE ENTER ESCAPE TAB BACKSPACE, LSHIFT RSHIFT LCONTROL
	RCONTROL LALT RALT, F1-F12, NUMPAD0-NUMPAD9, and dik:<code> for any other key. Names ignore case.
*/
struct FInputKeys
{
	// The key code, or -1 for an unknown name.
	static int FromName(const std::string& Name);
	// The name FromName reads back (dik:<code> for keys without one).
	static std::string ToName(int Key);
};
