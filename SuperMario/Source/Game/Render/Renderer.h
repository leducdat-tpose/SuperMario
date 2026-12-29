#pragma once
#include <Windows.h>
#include <d3d10.h>
#include <d3dx10.h>

#include "Texture.h"

/*
	FRenderer - the Direct3D 10 drawing of the game (moved out of the legacy CGame, unchanged): the
	device, swap chain and sprite batch, textures, Draw, the camera position, the font and the
	bounding-box switch. One instance (Get).
*/
class FRenderer
{
public:
	static FRenderer& Get();

	// Init DirectX and the sprite handler for the window.
	void Init(HWND hWnd, HINSTANCE hInstance);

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

	ID3D10Device* GetDirect3DDevice() { return this->pD3DDevice; }
	IDXGISwapChain* GetSwapChain() { return this->pSwapChain; }
	ID3D10RenderTargetView* GetRenderTargetView() { return this->pRenderTargetView; }
	ID3DX10Sprite* GetSpriteHandler() { return this->spriteObject; }
	ID3D10BlendState* GetAlphaBlending() { return pBlendStateAlpha; };
	int GetBackBufferWidth() { return backBufferWidth; }
	int GetBackBufferHeight() { return backBufferHeight; }
	void SetPointSamplerState();

	void SetCamPos(float x, float y) { cam_x = x; cam_y = y; }
	void GetCamPos(float& x, float& y) { x = cam_x; y = cam_y; }
	D3DXVECTOR3 GetCameraPositon()
	{
		this->GetCamPos(cameraPosition.x, cameraPosition.y);
		return this->cameraPosition;
	}

	void OnOffDisplayBoundingBox() { isDisplayBoundingBox *= -1; }
	int GetIsDisplayBoundingBox() const { return isDisplayBoundingBox; }

	ID3DX10Font* GetFont() { return this->font; }

	// The screen starts black and clears over DurationMs of game time (after a level switch).
	// Drawing only: the game does not wait for it.
	void StartFadeIn(float DurationMs);
	// The fade over what is drawn so far (call after the level, before overlays).
	void DrawFade();
	// Off: no fade (automation runs, so their screenshots do not depend on it, unless --fade).
	void SetFadeEnabled(bool bEnabled) { bFadeEnabled = bEnabled; }
	// Black at this opacity (0..1) over what is drawn so far, the whole screen (menu overlays).
	void DrawScreenTint(float Alpha);

	~FRenderer();

private:
	HWND hWnd = NULL;
	HINSTANCE hInstance = NULL;
	int backBufferWidth = 0;	// set during Direct3D initialization
	int backBufferHeight = 0;
	ID3D10Device* pD3DDevice = NULL;
	IDXGISwapChain* pSwapChain = NULL;
	ID3D10RenderTargetView* pRenderTargetView = NULL;
	ID3D10BlendState* pBlendStateAlpha = NULL;	// alpha blending state
	LPD3DX10SPRITE spriteObject = NULL;
	ID3DX10Font* font = NULL;
	ID3D10SamplerState* pPointSamplerState = NULL;
	float cam_x = 0.0f;
	float cam_y = 0.0f;
	D3DXVECTOR3 cameraPosition;
	int isDisplayBoundingBox = -1;
	bool EnsureBlackTexture();

	LPTEXTURE FadeTexture = nullptr;	// one black pixel, stretched over the screen
	bool bBlackTextureFailed = false;
	bool bFadeEnabled = true;
	ULONGLONG FadeStartMs = 0;
	float FadeDurationMs = 0;
};
