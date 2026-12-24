#include "Interactables/IVInteractable.h"

#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

AIVInteractable::AIVInteractable()
{
	bReplicates = true;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(SceneRoot);
	Interactable = CreateDefaultSubobject<UIVInteractableComponent>(TEXT("Interactable"));
}

void AIVInteractable::BeginPlay()
{
	Super::BeginPlay();
	for (const TPair<UStaticMeshComponent*, FName>& Part : Parts)
	{
		SetMaterialByName(*Part.Key, Part.Value);
	}
	RefreshVisual();
}

UStaticMeshComponent* AIVInteractable::AddPart(FName Name, const FVector& Location, const FVector& Scale, FName MaterialName)
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Part->SetupAttachment(SceneRoot);
	Part->SetStaticMesh(Cube.Object);
	Part->SetRelativeLocation(Location);
	Part->SetRelativeScale3D(Scale);
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parts.Emplace(Part, MaterialName);
	return Part;
}

void AIVInteractable::SetMaterialByName(UStaticMeshComponent& Component, FName MaterialName)
{
	if (UMaterialInterface* Material = IVFeedback::LoadMaterial(MaterialName))
	{
		Component.SetMaterial(0, Material);
	}
}
