#pragma once
#include <Windows.h>

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include "InputComponent.h"
#include "InputKeys.h"

#define KEYBOARD_BUFFER_SIZE 1024
#define KEYBOARD_STATE_SIZE 256

/*
	FInputSystem - the keyboard (DirectInput; moved out of the legacy CGame, unchanged) and the
	first connected XInput gamepad (its buttons are keys after the keyboard codes, EGamepadKey),
	or the automation's scripted keys (which replace both). Held keys are delivered every step, key events on the first
	step of a frame (ProcessKeyboard), to the current level's player controller; the inputs are
	recorded for replays.
*/
class FInputSystem
{
public:
	static FInputSystem& Get();

	void Init(HWND InWnd, HINSTANCE InInstance) { hWnd = InWnd; hInstance = InInstance; }
	void InitKeyboard();
	int IsKeyDown(int KeyCode);
	void ProcessKeyboard(bool bDeliverEvents = true);

private:
	HWND hWnd = NULL;
	HINSTANCE hInstance = NULL;
	LPDIRECTINPUT8 di = NULL;		// The DirectInput object
	LPDIRECTINPUTDEVICE8 didv = NULL;	// The keyboard device
	// Keyboard (the DirectInput state buffer, KEYBOARD_STATE_SIZE) then gamepad key states.
	BYTE keyStates[FInputKeys::Count] = {};
	BYTE deliveredKeyStates[FInputKeys::Count] = {};	// scripted input and gamepad: states when events were last delivered
	int GamepadIndex = -1;		// the XInput user index in use, -1 for none
	int GamepadRetryFrames = 0;	// frames until the next search for a pad (a search of empty slots is slow)
	// The gamepad's button states into keyStates (all up without a pad).
	void ReadGamepad();
	void DeliverGamepadEvents();
	DIDEVICEOBJECTDATA keyEvents[KEYBOARD_BUFFER_SIZE];	// Buffered keyboard data
	// To the current level's player controller: held keys (ProcessHeldInput) and key events (InputKey).
	void DeliverHeldKeys();
	void DeliverKey(EInputEvent Event, int KeyCode);
};
