#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IVFootprints.generated.h"

class AIVStudentCharacter;
class UStaticMeshComponent;

/**
 * 学生跑步留下的脚印，只给老师看。
 * 由老师自己的 HUD 在本地生成，不复制：位置从已经复制来的学生移动推算，学生那边完全没有。
 */
UCLASS(NotBlueprintable, Transient)
class IDENTITYVI_API AIVFootprints : public AActor
{
	GENERATED_BODY()

public:
	AIVFootprints();
	virtual void Tick(float DeltaSeconds) override;

	/** 目前看得到几个，给自动测试看。 */
	int32 GetNumVisible() const;

private:
	struct FPrint
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		double Time = -100.0;
	};
	struct FTrail
	{
		FVector Last = FVector::ZeroVector;
		bool bLeft = false;
		bool bStarted = false;
	};

	void Leave(const FVector& Floor, const FVector& Direction, bool bLeft);

	TArray<FPrint> Prints;
	TMap<TWeakObjectPtr<const AIVStudentCharacter>, FTrail> Trails;
};
