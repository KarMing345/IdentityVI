#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IVEffectsComponent.generated.h"

class AIVCharacterBase;
class AIVStudentCharacter;
class UPoseableMeshComponent;
class UStaticMeshComponent;

/**
 * 技能特效。只是表现，不复制：每个客户端根据放技能的通知和已经复制的移速原因自己画。
 * 模型和材质由 Tools/Art/import_effects.py 生成（SM_Fx*、M_Fx*）。
 */
UCLASS()
class IDENTITYVI_API UIVEffectsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVEffectsComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** 放出的一瞬间。 */
	void PlayAbility(uint8 Slot, AIVStudentCharacter* Target);
	/** 点名：在几秒内描出学生的轮廓，隔着墙也看得到，头上有光柱。只在老师自己的画面调用。 */
	void Outline(AIVStudentCharacter& Student, float Seconds);

	/** 重重落地：一圈灰尘。 */
	void PlayThud(const FVector& Place);

	/** 高亮互动目标时要跳过这些模型。 */
	static const FName MeshTag;
	/** 目前看得到几个，给自动测试看。 */
	int32 GetNumVisible() const;

private:
	using FUpdate = TFunction<void(UStaticMeshComponent&, float)>;
	struct FPiece
	{
		TWeakObjectPtr<UStaticMeshComponent> Mesh;
		double Start = 0.0;
		float Seconds = 1.f;
		/** 第二个参数 0 → 1。 */
		FUpdate Update;
	};
	struct FGhost
	{
		TWeakObjectPtr<UPoseableMeshComponent> Mesh;
		double Start = 0.0;
	};
	struct FOutline
	{
		TWeakObjectPtr<AIVStudentCharacter> Student;
		double EndTime = 0.0;
	};

	AIVCharacterBase& GetCharacter() const;
	UStaticMeshComponent* MakeMesh(const TCHAR* Name);
	void AddPiece(const TCHAR* MeshName, float Seconds, float Delay, FUpdate Update);
	void WhistleBolts();
	void ScoldMarks(const FVector& Mouth, const FVector& Aim);
	/** 一直留着、按状态显示或隐藏的模型。不需要时返回空。 */
	UStaticMeshComponent* Keep(FName Key, const TCHAR* MeshName, bool bShow);
	void TickState();
	void TickAimFan();
	/** 斩杀转身时，尺拖出的光。 */
	void TickRulerTrail();
	/** 晕倒的学生头上的星星。 */
	void TickFaintStars(const AIVStudentCharacter& Student);
	void AddGhost();

	TArray<FPiece> Pieces;
	TArray<FGhost> Ghosts;
	TArray<FOutline> Outlines;
	/** 开局就载入，第一次用技能时才不会卡一下。 */
	UPROPERTY(Transient) TArray<TObjectPtr<UObject>> Preloaded;
	UPROPERTY(Transient) TMap<FName, TObjectPtr<UStaticMeshComponent>> Kept;
	double NextGhostTime = 0.0;
	bool bThudded = false;
};
