#pragma once
#include <Windows.h>
#include <d3d10.h>
#include <d3dx10.h>
#include <unordered_map>
#include<string.h>
using namespace std;

#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>

#include "Texture.h"
#include "Textures.h"
#include "KeyEventHandler.h"
#include "Scene.h"
#include <string>

#define MAX_FRAME_RATE 100
#define KEYBOARD_BUFFER_SIZE 1024
#define KEYBOARD_STATE_SIZE 256



/*
	Our simple game framework
*/
class CGame
{
	static CGame* __instance;
	HWND hWnd;									// Window handle

	CTextures* textures = CTextures::GetInstance();

	int backBufferWidth = 0;					// Backbuffer width & height, will be set during Direct3D initialization
	int backBufferHeight = 0;

	ID3D10Device* pD3DDevice = NULL;
	IDXGISwapChain* pSwapChain = NULL;
	ID3D10RenderTargetView* pRenderTargetView = NULL;
	ID3D10BlendState* pBlendStateAlpha = NULL;			// To store alpha blending state

	LPD3DX10SPRITE spriteObject;						// Sprite handling object, BIG MYSTERY: it has to be in this place OR will lead to access violation in D3D11.dll ????

	LPDIRECTINPUT8       di;		// The DirectInput object         
	LPDIRECTINPUTDEVICE8 didv;		// The keyboard device 

	ID3DX10Font* font;

	BYTE  keyStates[KEYBOARD_STATE_SIZE];			// DirectInput keyboard state buffer 
	BYTE  deliveredKeyStates[KEYBOARD_STATE_SIZE] = {};	// scripted input: states when events were last delivered
	DIDEVICEOBJECTDATA keyEvents[KEYBOARD_BUFFER_SIZE];		// Buffered keyboard data

	LPKEYEVENTHANDLER keyHandler;

	float cam_x = 0.0f;
	float cam_y = 0.0f;

	int isDisplayBoundingBox = -1;
	int isPauseGame = -1;
	int isGameOver = -1;

	D3DXVECTOR3 cameraPosition;

	HINSTANCE hInstance;

	ID3D10SamplerState* pPointSamplerState;

	unordered_map<int, LPSCENE> scenes;
	int current_scene = -1;	// none until the first switch
	int next_scene = -1;
	std::string startLevelName;	// [SETTINGS] start

	void _ParseSection_SETTINGS(string line);
	void _ParseSection_SCENES(string line);

public:
	// Init DirectX, Sprite Handler
	void Init(HWND hWnd, HINSTANCE hInstance);

	//
	// Draw a portion or ALL the texture at position (x,y) on the screen. (x,y) is at the CENTER of the image
	// rect : if NULL, the whole texture will be drawn
	//        if NOT NULL, only draw that portion of the texture 
	void Draw(float x, float y, LPTEXTURE tex, RECT* rect = NULL, float alpha = 1.0f, int sprite_width = 0, int sprite_height = 0);

	void Draw(float x, float y, LPTEXTURE tex, int l, int t, int r, int b, float alpha = 1.0f, int sprite_width = 0, int sprite_height = 0)
	{
		RECT rect;
		rect.left = l;
		rect.top = t;
		rect.right = r;
		rect.bottom = b;
		this->Draw(x, y, tex, &rect, alpha, sprite_width, sprite_height);
	}

	LPTEXTURE LoadTexture(LPCWSTR texturePath);

	// Keyboard related functions 
	void InitKeyboard();
	int IsKeyDown(int KeyCode);
	void ProcessKeyboard(bool bDeliverEvents = true);
	void SetKeyHandler(LPKEYEVENTHANDLER handler) { keyHandler = handler; }


	ID3D10Device* GetDirect3DDevice() { return this->pD3DDevice; }
	IDXGISwapChain* GetSwapChain() { return this->pSwapChain; }
	ID3D10RenderTargetView* GetRenderTargetView() { return this->pRenderTargetView; }

	ID3DX10Sprite* GetSpriteHandler() { return this->spriteObject; }

	ID3D10BlendState* GetAlphaBlending() { return pBlendStateAlpha; };

	int GetBackBufferWidth() { return backBufferWidth; }
	int GetBackBufferHeight() { return backBufferHeight; }

	static CGame* GetInstance();

	void SetPointSamplerState();

	void SetCamPos(float x, float y) { cam_x = x; cam_y = y; }

	void PauseGame()
	{
		isPauseGame *= -1;
	}

	void SetIsGameOver(int isGameOver) { this->isGameOver = isGameOver; }

	int GetIsPauseGame() const { return isPauseGame; }

	int GetIsGameOver() const { return isGameOver; }

	void OnOffDisplayBoundingBox()
	{
		isDisplayBoundingBox *= -1;
	}

	int GetIsDisplayBoundingBox() const { return isDisplayBoundingBox; }

	void GetCamPos(float& x, float& y) { x = cam_x; y = cam_y; }

	ID3DX10Font* GetFont() { return this->font; }

	LPSCENE GetCurrentScene() { auto it = scenes.find(current_scene); return it != scenes.end() ? it->second : nullptr; }
	void Load(LPCWSTR gameFile);
	void SwitchScene();
	void InitiateSwitchScene(int scene_id);
	bool IsSceneSwitchPending() const { return next_scene >= 0 && next_scene != current_scene; }

	void _ParseSection_TEXTURES(string line);


	D3DXVECTOR3 GetCameraPositon() { 
		this->GetCamPos(cameraPosition.x, cameraPosition.y);
		return this->cameraPosition; 
	}

	~CGame();
};
typedef CGame* LPGAME;

