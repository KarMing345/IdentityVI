#include "Characters/IVMovementComponent.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"

FRotator UIVMovementComponent::ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const
{
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(CharacterOwner);
	const UIVInteractableComponent* Target = Student ? Student->GetInteraction()->GetActiveTarget() : nullptr;
	if (Target && Acceleration.IsNearlyZero())
	{
		const FVector Direction = (Target->GetOwner()->GetActorLocation() - Student->GetActorLocation()).GetSafeNormal2D();
		return Direction.IsNearlyZero() ? CurrentRotation : Direction.Rotation();
	}
	return Super::ComputeOrientToMovementRotation(CurrentRotation, DeltaTime, DeltaRotation);
}
