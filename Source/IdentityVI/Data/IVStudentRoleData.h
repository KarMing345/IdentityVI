#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "Engine/DataAsset.h"
#include "IVStudentRoleData.generated.h"

class UIVAbility;
class USkeletalMesh;
class UTexture2D;

/** 一个学生职业的倍率与外观。倍率 1 = 标准，1.15 = 快 15%。 */
UCLASS(BlueprintType)
class IDENTITYVI_API UIVStudentRoleData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Role") EIVStudentRole StudentRole = EIVStudentRole::None;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Role") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Role") FText Description;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rates") float DecodeRate = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rates") float VaultRate = 1.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Rates") float SupportRate = 1.f;	// 治疗与救人

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Role") TSubclassOf<UIVAbility> AbilityClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look") TSoftObjectPtr<UTexture2D> Icon;
};
