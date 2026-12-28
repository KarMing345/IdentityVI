#include "Characters/IVFootprints.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	constexpr double FootprintLifetimeSeconds = 6.0;
	constexpr double StepLength = 72.0;		// 跑步动作每一步的距离
	constexpr double FootOffset = 11.0;
	constexpr double FootprintRunSpeed = 230.0;		// 高于蹲走的 180
	constexpr double AboveFloor = 2.0;		// 不和地板、地毯重叠闪烁
}

AIVFootprints::AIVFootprints()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AIVFootprints::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		FTrail& Trail = Trails.FindOrAdd(Student);
		const FVector Location = Student->GetActorLocation();
		const bool bRunning = Student->GetStatus()->IsActive() && !Student->bIsCrouched && !Student->IsManeuvering() && Student->GetVelocity().SizeSquared2D() > FMath::Square(FootprintRunSpeed);
		if (!bRunning || !Trail.bStarted)
		{
			Trail.Last = Location;
			Trail.bStarted = bRunning;
			continue;
		}
		const FVector Moved = (Location - Trail.Last) * FVector(1.0, 1.0, 0.0);
		if (Moved.SizeSquared() < FMath::Square(StepLength))
		{
			continue;
		}
		Trail.Last = Location;
		if (Moved.SizeSquared() < FMath::Square(StepLength * 3.0))	// 更远就是被搬走，不是跑过去
		{
			Trail.bLeft = !Trail.bLeft;
			Leave(Location - FVector(0.0, 0.0, Student->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - AboveFloor), Moved.GetSafeNormal(), Trail.bLeft);
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	for (const FPrint& Print : Prints)
	{
		if (UStaticMeshComponent* Mesh = Print.Mesh.Get(); Mesh && Mesh->IsVisible())
		{
			const float Age = static_cast<float>((Now - Print.Time) / FootprintLifetimeSeconds);
			Mesh->SetVisibility(Age < 1.f);
			Mesh->SetCustomPrimitiveDataFloat(0, FMath::Square(FMath::Clamp(1.f - Age, 0.f, 1.f)));
		}
	}
}

void AIVFootprints::Leave(const FVector& Floor, const FVector& Direction, bool bLeft)
{
	// 先用已经淡掉的，不够才新建；三个人一直跑也只需要约一百个
	const double Now = GetWorld()->GetTimeSeconds();
	FPrint* Print = Prints.FindByPredicate([Now](const FPrint& Old) { return Now - Old.Time > FootprintLifetimeSeconds; });
	if (!Print)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetStaticMesh(IVFeedback::LoadMesh(TEXT("Footprint")));
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		Mesh->SetUsingAbsoluteLocation(true);
		Mesh->SetUsingAbsoluteRotation(true);
		Mesh->SetupAttachment(RootComponent);
		Mesh->RegisterComponent();
		Print = &Prints.AddDefaulted_GetRef();
		Print->Mesh = Mesh;
	}
	Print->Time = Now;
	if (UStaticMeshComponent* Mesh = Print->Mesh.Get())
	{
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Direction) * (bLeft ? -FootOffset : FootOffset);
		Mesh->SetWorldLocationAndRotation(Floor + Side, Direction.Rotation());
		Mesh->SetWorldScale3D(FVector(1.0, bLeft ? -1.0 : 1.0, 1.0));
		Mesh->SetCustomPrimitiveDataFloat(0, 1.f);
		Mesh->SetVisibility(true);
	}
}

int32 AIVFootprints::GetNumVisible() const
{
	return Prints.FilterByPredicate([](const FPrint& Print) { return Print.Mesh.IsValid() && Print.Mesh->IsVisible(); }).Num();
}
