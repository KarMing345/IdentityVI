#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "IVMovementComponent.generated.h"

/**
 * 站着互动（救人、治疗、破解、开门……）的学生会转向目标。只影响外观。
 * 必须写在移动组件里：联机合并移动包时会还原朝向，在别处转身会被抹掉。
 */
UCLASS()
class IDENTITYVI_API UIVMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

protected:
	virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;
};
