#include "LegacyDraw.h"

#include "Game.h"
#include "GameObject.h"
#include "Textures.h"

void DrawLegacyBoundingBox(const FVector2D& Location, const FBox2D& Box)
{
	CGame* Game = CGame::GetInstance();
	if (Game->GetIsDisplayBoundingBox() == -1) return;
	LPTEXTURE Texture = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	if (Texture == nullptr) return;
	RECT Rect;
	Rect.left = 0;
	Rect.top = 0;
	Rect.right = (int)Box.Max.X - (int)Box.Min.X;
	Rect.bottom = (int)Box.Max.Y - (int)Box.Min.Y;
	float CamX, CamY;
	Game->GetCamPos(CamX, CamY);
	Game->Draw(Location.X - CamX, Location.Y - CamY, Texture, &Rect, BBOX_ALPHA);
}
