#pragma once

#include "MathTypes.h"

// Draws Box like CGameObject::RenderBoundingBox (when bounding boxes are shown, key B in Debug):
// the box texture at the object's location, sized from the integer edges, as the legacy code did.
void DrawLegacyBoundingBox(const FVector2D& Location, const FBox2D& Box);
