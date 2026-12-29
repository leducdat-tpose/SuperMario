#include "InputSystem.h"

#include "AutomationDriver.h"
#include "Controller.h"
#include "Level.h"
#include "InputRecorder.h"
#include "debug.h"

#include <Xinput.h>
#pragma comment(lib, "Xinput.lib")

FInputSystem& FInputSystem::Get()
{
	static FInputSystem Instance;
	return Instance;
}

// The current level's player controller (none before the first level, or between levels).
static APlayerController* GetPlayerController()
{
	ULevel* Level = ULevel::GetCurrent();
	return Level != nullptr ? Level->GetPlayerController() : nullptr;
}

void FInputSystem::DeliverHeldKeys()
{
	if (APlayerController* Controller = GetPlayerController())
		Controller->ProcessHeldInput([this](int Key) { return IsKeyDown(Key) != 0; });
}

void FInputSystem::DeliverKey(EInputEvent Event, int KeyCode)
{
	if (APlayerController* Controller = GetPlayerController()) Controller->InputKey(KeyCode, Event);
}

int FInputSystem::IsKeyDown(int KeyCode)
{
	if (KeyCode < 0 || KeyCode >= FInputKeys::Count) return 0;
	return (keyStates[KeyCode] & 0x80) > 0;
}

void FInputSystem::ReadGamepad()
{
	memset(keyStates + EGamepadKey::First, 0, EGamepadKey::End - EGamepadKey::First);
	XINPUT_STATE State = {};
	if (GamepadIndex >= 0 && XInputGetState(GamepadIndex, &State) != ERROR_SUCCESS)
	{
		DebugOut(L"[INFO] Gamepad %d disconnected\n", GamepadIndex);
		GamepadIndex = -1;
	}
	if (GamepadIndex < 0)
	{
		if (GamepadRetryFrames-- > 0) return;
		GamepadRetryFrames = 120;
		for (DWORD Index = 0; Index < XUSER_MAX_COUNT && GamepadIndex < 0; Index++)
		{
			if (XInputGetState(Index, &State) == ERROR_SUCCESS)
			{
				GamepadIndex = (int)Index;
				DebugOut(L"[INFO] Gamepad %d connected\n", GamepadIndex);
			}
		}
		if (GamepadIndex < 0) return;
	}
	const XINPUT_GAMEPAD& Pad = State.Gamepad;
	struct FButton { WORD Mask; int Key; };
	static const FButton Buttons[] = {
		{ XINPUT_GAMEPAD_DPAD_UP, EGamepadKey::DPadUp }, { XINPUT_GAMEPAD_DPAD_DOWN, EGamepadKey::DPadDown },
		{ XINPUT_GAMEPAD_DPAD_LEFT, EGamepadKey::DPadLeft }, { XINPUT_GAMEPAD_DPAD_RIGHT, EGamepadKey::DPadRight },
		{ XINPUT_GAMEPAD_START, EGamepadKey::Start }, { XINPUT_GAMEPAD_BACK, EGamepadKey::Back },
		{ XINPUT_GAMEPAD_LEFT_THUMB, EGamepadKey::LeftThumb }, { XINPUT_GAMEPAD_RIGHT_THUMB, EGamepadKey::RightThumb },
		{ XINPUT_GAMEPAD_LEFT_SHOULDER, EGamepadKey::LeftShoulder }, { XINPUT_GAMEPAD_RIGHT_SHOULDER, EGamepadKey::RightShoulder },
		{ XINPUT_GAMEPAD_A, EGamepadKey::A }, { XINPUT_GAMEPAD_B, EGamepadKey::B },
		{ XINPUT_GAMEPAD_X, EGamepadKey::X }, { XINPUT_GAMEPAD_Y, EGamepadKey::Y },
	};
	for (const FButton& Button : Buttons)
	{
		if (Pad.wButtons & Button.Mask) keyStates[Button.Key] = 0x80;
	}
	if (Pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) keyStates[EGamepadKey::LeftTrigger] = 0x80;
	if (Pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) keyStates[EGamepadKey::RightTrigger] = 0x80;
	// The stick counts as pressed in a direction past the dead zone (both on a diagonal).
	const int DeadZone = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
	if (Pad.sThumbLY > DeadZone) keyStates[EGamepadKey::LeftStickUp] = 0x80;
	if (Pad.sThumbLY < -DeadZone) keyStates[EGamepadKey::LeftStickDown] = 0x80;
	if (Pad.sThumbLX < -DeadZone) keyStates[EGamepadKey::LeftStickLeft] = 0x80;
	if (Pad.sThumbLX > DeadZone) keyStates[EGamepadKey::LeftStickRight] = 0x80;
}

void FInputSystem::InitKeyboard()
{
	HRESULT hr = DirectInput8Create(this->hInstance, DIRECTINPUT_VERSION, IID_IDirectInput8, (VOID**)&di, NULL);
	if (hr != DI_OK)
	{
		DebugOut(L"[ERROR] DirectInput8Create failed!\n");
		return;
	}

	hr = di->CreateDevice(GUID_SysKeyboard, &didv, NULL);
	if (hr != DI_OK)
	{
		DebugOut(L"[ERROR] CreateDevice failed!\n");
		return;
	}

	// Set the data format to "keyboard format" - a predefined data format 
	//
	// A data format specifies which controls on a device we
	// are interested in, and how they should be reported.
	//
	// This tells DirectInput that we will be passing an array
	// of 256 bytes to IDirectInputDevice::GetDeviceState.

	hr = didv->SetDataFormat(&c_dfDIKeyboard);

	hr = didv->SetCooperativeLevel(hWnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);


	// IMPORTANT STEP TO USE BUFFERED DEVICE DATA!
	//
	// DirectInput uses unbuffered I/O (buffer size = 0) by default.
	// If you want to read buffered data, you need to set a nonzero
	// buffer size.
	//
	// Set the buffer size to DINPUT_BUFFERSIZE (defined above) elements.
	//
	// The buffer size is a DWORD property associated with the device.
	DIPROPDWORD dipdw;

	dipdw.diph.dwSize = sizeof(DIPROPDWORD);
	dipdw.diph.dwHeaderSize = sizeof(DIPROPHEADER);
	dipdw.diph.dwObj = 0;
	dipdw.diph.dwHow = DIPH_DEVICE;
	dipdw.dwData = KEYBOARD_BUFFER_SIZE;

	hr = didv->SetProperty(DIPROP_BUFFERSIZE, &dipdw.diph);

	hr = didv->Acquire();
	if (hr != DI_OK)
	{
		DebugOut(L"[ERROR] DINPUT8::Acquire failed!\n");
		return;
	}

	DebugOut(L"[INFO] Keyboard has been initialized successfully\n");
}

// KeyState (held keys) runs on every simulation step; OnKeyDown/OnKeyUp events only when
// bDeliverEvents is true, which the engine passes on the first step of a rendered frame.
void FInputSystem::ProcessKeyboard(bool bDeliverEvents)
{
	HRESULT hr;

	// Scripted input replaces the physical keyboard entirely.
	FAutomationDriver* automation = FAutomationDriver::Get();
	if (automation->IsActive())
	{
		// Replay of a frame whose keyboard could not be read: process no input, like the original.
		if (automation->IsNoInputFrame())
		{
			FInputRecorder::Get()->MarkNoInput();
			return;
		}
		memcpy(keyStates, automation->GetKeyStates(), sizeof(keyStates));

		FInputRecorder::Get()->SetKeyStates(keyStates);
		DeliverHeldKeys();
		if (!bDeliverEvents) return;

		if (automation->HasFrameEvents())
		{
			// Replay: the recorded events, in their original order.
			for (const auto& keyEvent : automation->GetFrameEvents())
			{
				FInputRecorder::Get()->AddEvent(keyEvent.first, keyEvent.second);
				if (keyEvent.second) DeliverKey(EInputEvent::Pressed, keyEvent.first);
				else DeliverKey(EInputEvent::Released, keyEvent.first);
			}
			return;
		}

		// Script: events derived from state changes since the last time events were delivered.
		for (int keyCode = 0; keyCode < FInputKeys::Count; keyCode++)
		{
			bool wasDown = (deliveredKeyStates[keyCode] & 0x80) != 0;
			bool isDown = (keyStates[keyCode] & 0x80) != 0;
			if (isDown && !wasDown) { FInputRecorder::Get()->AddEvent(keyCode, true); DeliverKey(EInputEvent::Pressed, keyCode); }
			else if (!isDown && wasDown) { FInputRecorder::Get()->AddEvent(keyCode, false); DeliverKey(EInputEvent::Released, keyCode); }
		}
		memcpy(deliveredKeyStates, keyStates, sizeof(keyStates));
		return;
	}

	// No keyboard device (DirectInput failed to start): the gamepad alone, or no input (no crash).
	if (didv == NULL)
	{
		memset(keyStates, 0, KEYBOARD_STATE_SIZE);
		if (GetForegroundWindow() == hWnd) ReadGamepad();
		else memset(keyStates + EGamepadKey::First, 0, EGamepadKey::End - EGamepadKey::First);	// released on focus loss
		if (GamepadIndex < 0)
		{
			FInputRecorder::Get()->MarkNoInput();
			return;
		}
		FInputRecorder::Get()->SetKeyStates(keyStates);
		DeliverHeldKeys();
		if (bDeliverEvents) DeliverGamepadEvents();
		return;
	}

	// Collect all key states first
	hr = didv->GetDeviceState(KEYBOARD_STATE_SIZE, keyStates);
	if (FAILED(hr))
	{
		// If the keyboard lost focus or was not acquired then try to get control back.
		if ((hr == DIERR_INPUTLOST) || (hr == DIERR_NOTACQUIRED))
		{
			HRESULT h = didv->Acquire();
			if (h == DI_OK)
			{
				DebugOut(L"[INFO] Keyboard re-acquired!\n");
			}
			else
			{
				FInputRecorder::Get()->MarkNoInput();
				return;
			}
		}
		else
		{
			//DebugOut(L"[ERROR] DINPUT::GetDeviceState failed. Error: %d\n", hr);
			FInputRecorder::Get()->MarkNoInput();
			return;
		}
	}

	// The gamepad only while the game window has focus, like the keyboard.
	if (GetForegroundWindow() == hWnd) ReadGamepad();
	else memset(keyStates + EGamepadKey::First, 0, EGamepadKey::End - EGamepadKey::First);
	FInputRecorder::Get()->SetKeyStates(keyStates);
	DeliverHeldKeys();
	if (!bDeliverEvents) return;	// buffered events stay queued for the next frame's first step

	// Collect all buffered events
	DWORD dwElements = KEYBOARD_BUFFER_SIZE;
	hr = didv->GetDeviceData(sizeof(DIDEVICEOBJECTDATA), keyEvents, &dwElements, 0);
	if (FAILED(hr))
	{
		DebugOut(L"[ERROR] DINPUT::GetDeviceData failed. Error: %d\n", hr);
		return;
	}

	// Scan through all buffered events, check if the key is pressed or released
	for (DWORD i = 0; i < dwElements; i++)
	{
		int KeyCode = keyEvents[i].dwOfs;
		int KeyState = keyEvents[i].dwData;
		FInputRecorder::Get()->AddEvent(KeyCode, (KeyState & 0x80) > 0);
		if ((KeyState & 0x80) > 0)
			DeliverKey(EInputEvent::Pressed, KeyCode);
		else
			DeliverKey(EInputEvent::Released, KeyCode);
	}

	DeliverGamepadEvents();
}

// The gamepad has no event buffer: its events are the changes since the last delivery.
void FInputSystem::DeliverGamepadEvents()
{
	for (int KeyCode = EGamepadKey::First; KeyCode < EGamepadKey::End; KeyCode++)
	{
		bool bWasDown = (deliveredKeyStates[KeyCode] & 0x80) != 0;
		bool bIsDown = (keyStates[KeyCode] & 0x80) != 0;
		if (bIsDown == bWasDown) continue;
		FInputRecorder::Get()->AddEvent(KeyCode, bIsDown);
		DeliverKey(bIsDown ? EInputEvent::Pressed : EInputEvent::Released, KeyCode);
		deliveredKeyStates[KeyCode] = keyStates[KeyCode];
	}
}
