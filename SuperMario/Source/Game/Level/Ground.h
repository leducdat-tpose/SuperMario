#pragma once

#include "Actor.h"

class UBoxComponent;
class CSprite;

#define GROUND_BBOX_WIDTH 16
#define GROUND_BBOX_HEIGHT 16

/*
	AGround - one solid 16x16 tile of the level (moved from the legacy CGround): blocking from every
	side, drawn as its map sprite. Static: it never ticks.
*/
class AGround : public AActor
{
public:
	AGround();
	void Init(int InSpriteId);
	void Render() const override;

private:
	UBoxComponent* Box = nullptr;
	int SpriteId = 0;
	CSprite* Sprite = nullptr;
};
