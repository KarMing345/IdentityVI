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
	/** GDD 的职业数值；蓝图没有另外指定时使用，永远不为空。 */
	static const UIVStudentRoleData& GetBuiltIn(EIVStudentRole Role);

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

UCLASS()
class UIVRole_Scholar : public UIVStudentRoleData
{
	GENERATED_BODY()

public:
	UIVRole_Scholar();
};

UCLASS()
class UIVRole_Athlete : public UIVStudentRoleData
{
	GENERATED_BODY()

public:
	UIVRole_Athlete();
};

UCLASS()
class UIVRole_Monitor : public UIVStudentRoleData
{
	GENERATED_BODY()

public:
	UIVRole_Monitor();
};
