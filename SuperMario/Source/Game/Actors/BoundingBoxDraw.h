#pragma once

#include "MathTypes.h"

#define ID_TEX_BBOX -100		// special texture to draw object bounding boxes
#define BBOX_ALPHA 0.25f		// bounding box transparency

// Draws Box when bounding boxes are shown (key I in Debug, automation "bbox"): the box texture at
// the actor's location, sized from the integer edges (as the legacy objects drew it).
void DrawBoundingBox(const FVector2D& Location, const FBox2D& Box);
