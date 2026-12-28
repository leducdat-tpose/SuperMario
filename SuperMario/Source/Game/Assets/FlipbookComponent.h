#pragma once

#include <string>

#include "ActorComponent.h"

class UFlipbook;

/*
	UFlipbookComponent - draws the owner's animation by name (Unreal style Paper2D flipbook
	component): SetCharacter("Goomba") once, then Play("Walking") picks Content/Flipbooks/Goomba/
	Walking. Choosing the animation is drawing state, so Play may be called from a const Render.
	Playback (current frame) is shared per flipbook, see UFlipbook.
*/
class UFlipbookComponent : public USceneComponent
{
public:
	void SetCharacter(const std::string& InCharacter) { Character = InCharacter; Current = nullptr; CurrentName.clear(); }
	const std::string& GetCharacter() const { return Character; }

	// Shows the animation Name of the character (looked up once per change).
	void Play(const std::string& Name) const;
	const std::string& GetCurrentName() const { return CurrentName; }

	// Draws the current animation at the component's location, or at (X, Y).
	void Render() const;
	void RenderAt(float X, float Y) const;

private:
	std::string Character;
	mutable std::string CurrentName;
	mutable UFlipbook* Current = nullptr;
};
