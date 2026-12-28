#pragma once

#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractableComponent.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVStudentCharacter.generated.h"

class AIVTeacherCharacter;
class UIVCalibrationComponent;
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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual bool CanAct() const override;
	virtual void PlayAbilityVisuals(uint8 Slot, AIVStudentCharacter* Target) override;
	/** 有职业版本的动作名，例如 Run → Athlete_Run。 */
	FName GetMoveName(const TCHAR* Move) const;

	UFUNCTION(BlueprintPure, Category = "IV") UIVStudentStatusComponent* GetStatus() const { return Status; }
	UIVNoiseComponent* GetNoise() const { return Noise; }
	/** 在椅子上被淘汰：晕倒滑下来，一直趴在那里。返回已经几秒，没有则为负数。所有客户端都知道。 */
	float GetCollapseTime() const { return CollapseServerTime > 0.0 ? static_cast<float>(GetServerTime() - CollapseServerTime) : -1.f; }
	UIVCalibrationComponent* GetCalibration() const { return Calibration; }
	UIVInteractableComponent* GetHealTarget() const { return Interactable; }

	/** 仅服务器：记录一次翻越；连续翻同一处太多次会暂时封闭。 */
	void NoteVault(AActor* VaultPoint);
	bool IsVaultBlocked(const AActor* VaultPoint) const;

	/** 永远不为空；没有职业时返回全部倍率为 1 的默认值。 */
	const UIVStudentRoleData& GetRoleData() const;

	// ---- IIVInteractionRules ----
	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

protected:
	virtual float GetBaseSpeed() const override;
public:
	virtual float GetIntroSeconds() const override;
protected:

	/** 动画、音效、特效在蓝图里做。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV")
	void OnStudentStateChanged(EIVStudentState OldState, EIVStudentState NewState);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVStudentStatusComponent> Status;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVNoiseComponent> Noise;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVCalibrationComponent> Calibration;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVInteractableComponent> Interactable;

	UPROPERTY(EditDefaultsOnly, Category = "IV") TArray<TObjectPtr<UIVStudentRoleData>> Roles;

private:
	UFUNCTION() void HandleStateChanged(EIVStudentState OldState, EIVStudentState NewState);
	void HandleStateChangedOnServer(EIVStudentState OldState, EIVStudentState NewState);
	void PlayStateVisuals(EIVStudentState OldState, EIVStudentState NewState);
	void TickSelfRecovery();
	void TickCollapse();

	UPROPERTY(Replicated) TObjectPtr<AActor> BlockedVault;
	UPROPERTY(Replicated) double VaultBlockedUntil = 0.0;
	TWeakObjectPtr<AActor> LastVault;
	int32 VaultRepeatCount = 0;
	UPROPERTY(Replicated) double CollapseServerTime = 0.0;
	float SeenCollapse = 0.f;
	FTimerHandle RecoveryTimer;
	/** 目前穿的是哪个职业的模型。 */
	EIVStudentRole ShownRole = EIVStudentRole::None;
};
