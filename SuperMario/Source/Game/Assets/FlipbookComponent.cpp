#include "FlipbookComponent.h"

#include "AssetManager.h"

void UFlipbookComponent::Play(const std::string& Name) const
{
	if (Current != nullptr && Name == CurrentName) return;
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
