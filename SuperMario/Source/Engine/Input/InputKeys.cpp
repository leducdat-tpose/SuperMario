#include "InputKeys.h"

#include <cstdlib>
#include <cstring>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

namespace
{
	struct FKeyName { const char* Name; int Code; };
	const FKeyName GKeys[] = {
		{ "A", DIK_A }, { "B", DIK_B }, { "C", DIK_C }, { "D", DIK_D }, { "E", DIK_E }, { "F", DIK_F },
		{ "G", DIK_G }, { "H", DIK_H }, { "I", DIK_I }, { "J", DIK_J }, { "K", DIK_K }, { "L", DIK_L },
		{ "M", DIK_M }, { "N", DIK_N }, { "O", DIK_O }, { "P", DIK_P }, { "Q", DIK_Q }, { "R", DIK_R },
		{ "S", DIK_S }, { "T", DIK_T }, { "U", DIK_U }, { "V", DIK_V }, { "W", DIK_W }, { "X", DIK_X },
		{ "Y", DIK_Y }, { "Z", DIK_Z },
		{ "0", DIK_0 }, { "1", DIK_1 }, { "2", DIK_2 }, { "3", DIK_3 }, { "4", DIK_4 },
		{ "5", DIK_5 }, { "6", DIK_6 }, { "7", DIK_7 }, { "8", DIK_8 }, { "9", DIK_9 },
		{ "LEFT", DIK_LEFT }, { "RIGHT", DIK_RIGHT }, { "UP", DIK_UP }, { "DOWN", DIK_DOWN },
		{ "SPACE", DIK_SPACE }, { "ENTER", DIK_RETURN }, { "ESCAPE", DIK_ESCAPE }, { "TAB", DIK_TAB },
		{ "BACKSPACE", DIK_BACK }, { "LSHIFT", DIK_LSHIFT }, { "RSHIFT", DIK_RSHIFT },
		{ "LCONTROL", DIK_LCONTROL }, { "RCONTROL", DIK_RCONTROL }, { "LALT", DIK_LMENU }, { "RALT", DIK_RMENU },
		{ "F1", DIK_F1 }, { "F2", DIK_F2 }, { "F3", DIK_F3 }, { "F4", DIK_F4 }, { "F5", DIK_F5 }, { "F6", DIK_F6 },
		{ "F7", DIK_F7 }, { "F8", DIK_F8 }, { "F9", DIK_F9 }, { "F10", DIK_F10 }, { "F11", DIK_F11 }, { "F12", DIK_F12 },
		{ "NUMPAD0", DIK_NUMPAD0 }, { "NUMPAD1", DIK_NUMPAD1 }, { "NUMPAD2", DIK_NUMPAD2 }, { "NUMPAD3", DIK_NUMPAD3 },
		{ "NUMPAD4", DIK_NUMPAD4 }, { "NUMPAD5", DIK_NUMPAD5 }, { "NUMPAD6", DIK_NUMPAD6 }, { "NUMPAD7", DIK_NUMPAD7 },
		{ "NUMPAD8", DIK_NUMPAD8 }, { "NUMPAD9", DIK_NUMPAD9 },
		{ "GAMEPAD_DPAD_UP", EGamepadKey::DPadUp }, { "GAMEPAD_DPAD_DOWN", EGamepadKey::DPadDown },
		{ "GAMEPAD_DPAD_LEFT", EGamepadKey::DPadLeft }, { "GAMEPAD_DPAD_RIGHT", EGamepadKey::DPadRight },
		{ "GAMEPAD_START", EGamepadKey::Start }, { "GAMEPAD_BACK", EGamepadKey::Back },
		{ "GAMEPAD_LTHUMB", EGamepadKey::LeftThumb }, { "GAMEPAD_RTHUMB", EGamepadKey::RightThumb },
		{ "GAMEPAD_LB", EGamepadKey::LeftShoulder }, { "GAMEPAD_RB", EGamepadKey::RightShoulder },
		{ "GAMEPAD_A", EGamepadKey::A }, { "GAMEPAD_B", EGamepadKey::B },
		{ "GAMEPAD_X", EGamepadKey::X }, { "GAMEPAD_Y", EGamepadKey::Y },
		{ "GAMEPAD_LT", EGamepadKey::LeftTrigger }, { "GAMEPAD_RT", EGamepadKey::RightTrigger },
		{ "GAMEPAD_LSTICK_UP", EGamepadKey::LeftStickUp }, { "GAMEPAD_LSTICK_DOWN", EGamepadKey::LeftStickDown },
		{ "GAMEPAD_LSTICK_LEFT", EGamepadKey::LeftStickLeft }, { "GAMEPAD_LSTICK_RIGHT", EGamepadKey::LeftStickRight },
	};
}

int FInputKeys::FromName(const std::string& Name)
{
	for (const FKeyName& Key : GKeys)
	{
		if (_stricmp(Key.Name, Name.c_str()) == 0) return Key.Code;
	}
	if (_strnicmp(Name.c_str(), "dik:", 4) == 0 && Name.size() > 4)
	{
		char* End = nullptr;
		long Code = strtol(Name.c_str() + 4, &End, 10);
		if (*End == '\0' && Code > 0 && Code < 256) return (int)Code;
	}
	return -1;
}

std::string FInputKeys::ToName(int Key)
{
	for (const FKeyName& Entry : GKeys)
	{
		if (Entry.Code == Key) return Entry.Name;
	}
	return "dik:" + std::to_string(Key);
}
