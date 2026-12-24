#pragma once

#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractableComponent.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVStudentCharacter.generated.h"

class AIVTeacherCharacter;
class UIVNoiseComponent;
class UIVStudentRoleData;
class UIVStudentStatusComponent;

/**
 * 学生本身也是可交互物：
 * 队友对"受警告 / 倒地"的学生长按 = 治疗 / 扶起；老师对"倒地"的学生按下 = 抱起。
 */
UCLASS()
class IDENTITYVI_API AIVStudentCharacter : public AIVCharacterBase, public IIVInteractionRules
{
	GENERATED_BODY()

public:
	AIVStudentCharacter();

	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;
	virtual bool CanAct() const override;

	UFUNCTION(BlueprintPure, Category = "IV") UIVStudentStatusComponent* GetStatus() const { return Status; }
	UIVNoiseComponent* GetNoise() const { return Noise; }

	/** 永远不为空；没有职业时返回全部倍率为 1 的默认值。 */
	const UIVStudentRoleData& GetRoleData() const;

	// ---- IIVInteractionRules ----
	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

protected:
	virtual float GetBaseSpeed() const override;

	/** 动画、音效、特效在蓝图里做。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV")
	void OnStudentStateChanged(EIVStudentState OldState, EIVStudentState NewState);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVStudentStatusComponent> Status;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVNoiseComponent> Noise;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVInteractableComponent> Interactable;

	UPROPERTY(EditDefaultsOnly, Category = "IV") TArray<TObjectPtr<UIVStudentRoleData>> Roles;

private:
	UFUNCTION() void HandleStateChanged(EIVStudentState OldState, EIVStudentState NewState);
	void HandleStateChangedOnServer(EIVStudentState OldState, EIVStudentState NewState);
};
