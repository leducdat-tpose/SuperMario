#include "InputSystem.h"

#include "AutomationDriver.h"
#include "Controller.h"
#include "Level.h"
#include "InputRecorder.h"
#include "debug.h"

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
	return (keyStates[KeyCode] & 0x80) > 0;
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
		for (int keyCode = 0; keyCode < KEYBOARD_STATE_SIZE; keyCode++)
		{
			bool wasDown = (deliveredKeyStates[keyCode] & 0x80) != 0;
			bool isDown = (keyStates[keyCode] & 0x80) != 0;
			if (isDown && !wasDown) { FInputRecorder::Get()->AddEvent(keyCode, true); DeliverKey(EInputEvent::Pressed, keyCode); }
			else if (!isDown && wasDown) { FInputRecorder::Get()->AddEvent(keyCode, false); DeliverKey(EInputEvent::Released, keyCode); }
		}
		memcpy(deliveredKeyStates, keyStates, sizeof(keyStates));
		return;
	}

	// No keyboard device (DirectInput failed to start): no input, but no crash.
	if (didv == NULL)
	{
		FInputRecorder::Get()->MarkNoInput();
		return;
	}

	// Collect all key states first
	hr = didv->GetDeviceState(sizeof(keyStates), keyStates);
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
}
