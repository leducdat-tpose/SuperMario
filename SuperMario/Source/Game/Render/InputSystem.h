#pragma once
#include <Windows.h>

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include "KeyEventHandler.h"

#define KEYBOARD_BUFFER_SIZE 1024
#define KEYBOARD_STATE_SIZE 256

/*
	FInputSystem - the keyboard (DirectInput; moved out of the legacy CGame, unchanged), or the
	automation's scripted keys. Held keys go to the key handler every step, key events on the first
	step of a frame (ProcessKeyboard); the inputs are recorded for replays.
*/
class FInputSystem
{
public:
	static FInputSystem& Get();

	void Init(HWND InWnd, HINSTANCE InInstance) { hWnd = InWnd; hInstance = InInstance; }
	void InitKeyboard();
	int IsKeyDown(int KeyCode);
	void ProcessKeyboard(bool bDeliverEvents = true);
	void SetKeyHandler(LPKEYEVENTHANDLER handler) { keyHandler = handler; }

private:
	HWND hWnd = NULL;
	HINSTANCE hInstance = NULL;
	LPDIRECTINPUT8 di = NULL;		// The DirectInput object
	LPDIRECTINPUTDEVICE8 didv = NULL;	// The keyboard device
	BYTE keyStates[KEYBOARD_STATE_SIZE] = {};			// DirectInput keyboard state buffer
	BYTE deliveredKeyStates[KEYBOARD_STATE_SIZE] = {};	// scripted input: states when events were last delivered
	DIDEVICEOBJECTDATA keyEvents[KEYBOARD_BUFFER_SIZE];	// Buffered keyboard data
	LPKEYEVENTHANDLER keyHandler = NULL;
};
