#include "Interactables/IVInteractable.h"

#include "Components/StaticMeshComponent.h"

AIVInteractable::AIVInteractable()
{
	bReplicates = true;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Interactable = CreateDefaultSubobject<UIVInteractableComponent>(TEXT("Interactable"));
}
