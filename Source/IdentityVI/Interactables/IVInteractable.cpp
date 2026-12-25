#include "Interactables/IVInteractable.h"

#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

AIVInteractable::AIVInteractable()
{
	bReplicates = true;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(SceneRoot);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Interactable = CreateDefaultSubobject<UIVInteractableComponent>(TEXT("Interactable"));
}

void AIVInteractable::BeginPlay()
{
	Super::BeginPlay();
	DefaultVisualMesh = Visual->GetStaticMesh();
	RefreshVisual();
}

void AIVInteractable::SetAltVisual(bool bAlt)
{
	if (!DefaultVisualMesh)
	{
		DefaultVisualMesh = Visual->GetStaticMesh();	// 复制的状态可能比 BeginPlay 先到
	}
	Visual->SetStaticMesh(bAlt && AltVisualMesh ? AltVisualMesh : DefaultVisualMesh);
}

void AIVInteractable::SetMaterialByName(UStaticMeshComponent& Component, FName MaterialName)
{
	if (UMaterialInterface* Material = IVFeedback::LoadMaterial(MaterialName))
	{
		Component.SetMaterial(0, Material);
	}
}
