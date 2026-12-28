#pragma once

#include "Texture.h"
#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"

class CSprite
{
	int id;				// Sprite ID in the sprite database

	int left;
	int top;
	int right;
	int bottom;

	LPTEXTURE texture;
	D3DX10_SPRITE sprite;
	D3DXMATRIX matScaling;
public:
	CSprite(int id, int left, int top, int right, int bottom, LPTEXTURE tex);

	void Draw(float x, float y);
	void Draw(float x, float y, float alpha);
	int GetID() const { return id; };
};

typedef CSprite* LPSPRITE;