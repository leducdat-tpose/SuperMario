#include "GameplayActor.h"

#include "FlipbookComponent.h"

AGameplayActor::AGameplayActor(const char* Character)
{
	Sprite = CreateComponent<UFlipbookComponent>("Sprite");
	Sprite->AttachTo(GetRootComponent());
	Sprite->SetCharacter(Character);
}
