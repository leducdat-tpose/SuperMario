#include "BoundingBoxDraw.h"

#include "GameInstance.h"
#include "InputSystem.h"
#include "Renderer.h"
#include "Textures.h"

void DrawBoundingBox(const FVector2D& Location, const FBox2D& Box)
{
	if (FRenderer::Get().GetIsDisplayBoundingBox() == -1) return;
	LPTEXTURE Texture = CTextures::GetInstance()->Get(ID_TEX_BBOX);
	if (Texture == nullptr) return;
	RECT Rect;
	Rect.left = 0;
	Rect.top = 0;
	Rect.right = (int)Box.Max.X - (int)Box.Min.X;
	Rect.bottom = (int)Box.Max.Y - (int)Box.Min.Y;
	float CamX, CamY;
	FRenderer::Get().GetCamPos(CamX, CamY);
	FRenderer::Get().Draw(Location.X - CamX, Location.Y - CamY, Texture, &Rect, BBOX_ALPHA);
}
