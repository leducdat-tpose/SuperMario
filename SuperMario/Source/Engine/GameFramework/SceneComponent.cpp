#include "ActorComponent.h"

#include <algorithm>

#include "Log.h"

USceneComponent::~USceneComponent()
{
	// Children keep their world location: computed while this component is still intact.
	std::vector<USceneComponent*> Attached = Children;
	for (USceneComponent* Child : Attached) Child->AttachTo(nullptr);
	Detach();
}

void USceneComponent::Detach()
{
	if (Parent == nullptr) return;
	std::vector<USceneComponent*>& Siblings = Parent->Children;
	Siblings.erase(std::remove(Siblings.begin(), Siblings.end(), this), Siblings.end());
	Parent = nullptr;
}

bool USceneComponent::AttachTo(USceneComponent* InParent, const FVector2D& Offset)
{
	if (InParent == nullptr)
	{
		RelativeLocation = GetWorldLocation();
		Detach();
		return true;
	}

	for (USceneComponent* Ancestor = InParent; Ancestor != nullptr; Ancestor = Ancestor->Parent)
	{
		if (Ancestor == this)
		{
			LOG(LogScene, Error, "AttachTo refused: attaching %s to %s would create a cycle", GetName().c_str(), InParent->GetName().c_str());
			return false;
		}
	}

	Detach();
	Parent = InParent;
	Parent->Children.push_back(this);
	RelativeLocation = Offset;
	return true;
}
