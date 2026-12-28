#include "FlipbookComponent.h"

#include "AssetManager.h"

void UFlipbookComponent::Play(const std::string& Name) const
{
	// Also when the last lookup failed: a missing flipbook is reported once, not every frame.
	if (Name == CurrentName && (Current != nullptr || !CurrentName.empty())) return;
	CurrentName = Name;
	Current = UAssetManager::Get().FindFlipbook(Character + "/" + Name);
}

void UFlipbookComponent::Render() const
{
	FVector2D Location = GetWorldLocation();
	RenderAt(Location.X, Location.Y);
}

void UFlipbookComponent::RenderAt(float X, float Y) const
{
	if (Current != nullptr) Current->Render(X, Y);
}
