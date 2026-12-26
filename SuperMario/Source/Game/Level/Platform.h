#pragma once

#include "Actor.h"

class UBoxComponent;

/*
	APlatform - a row of cells the player stands on (moved from the legacy CPlatform). A soft
	platform blocks only from above (one-way); a hard one from every side. Its box starts at the left
	edge of its first cell (the location is that cell's centre), as the legacy box did. Static.
*/
class APlatform : public AActor
{
public:
	APlatform();
	void Init(float InCellWidth, float InCellHeight, int InLength, int InSpriteBegin, int InSpriteMiddle, int InSpriteEnd, bool bInHard);
	void Render() const override;

private:
	void RenderBoundingBox() const;

	UBoxComponent* Box = nullptr;
	int Length = 0;
	float CellWidth = 0, CellHeight = 0;
	int SpriteIdBegin = 0, SpriteIdMiddle = 0, SpriteIdEnd = 0;
};
