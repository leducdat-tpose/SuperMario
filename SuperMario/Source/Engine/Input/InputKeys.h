#pragma once

#include <string>

/*
	FInputKeys - key names for config files and automation scripts, as DirectInput key codes:
	A-Z, 0-9, LEFT RIGHT UP DOWN, SPACE ENTER ESCAPE TAB BACKSPACE, LSHIFT RSHIFT LCONTROL
	RCONTROL LALT RALT, F1-F12, NUMPAD0-NUMPAD9, and dik:<code> for any other key. Names ignore case.

	Gamepad buttons (XInput, the first connected pad) are keys too, after the keyboard codes:
	GAMEPAD_A B X Y, GAMEPAD_START BACK, GAMEPAD_LB RB LT RT, GAMEPAD_LTHUMB RTHUMB (stick
	clicks), GAMEPAD_DPAD_UP DOWN LEFT RIGHT, and the left stick as GAMEPAD_LSTICK_UP DOWN LEFT RIGHT.
*/
namespace EGamepadKey
{
	enum : int
	{
		First = 256,
		DPadUp = First, DPadDown, DPadLeft, DPadRight, Start, Back, LeftThumb, RightThumb,
		LeftShoulder, RightShoulder, A, B, X, Y, LeftTrigger, RightTrigger,
		LeftStickUp, LeftStickDown, LeftStickLeft, LeftStickRight,
		End
	};
}

struct FInputKeys
{
	// Key codes are 0..Count-1: DirectInput keyboard codes below 256, then the gamepad keys.
	static constexpr int Count = 512;
	static_assert(EGamepadKey::End <= Count, "gamepad keys must fit");

	// The key code, or -1 for an unknown name.
	static int FromName(const std::string& Name);
	// The name FromName reads back (dik:<code> for keys without one).
	static std::string ToName(int Key);
};
