#pragma once

#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVExitDoor.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** 出口门。学生按住鼠标左键占用键盘，再逐位输入数字；正确的数字会保留。 */
UCLASS()
class IDENTITYVI_API AIVExitDoor : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVExitDoor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	/** 仅服务器：提交下一位数字，验证需要时间；验证中的重复提交会被忽略。 */
	void SubmitDigit(int32 Digit);

	UFUNCTION(BlueprintPure, Category = "IV") bool IsOpen() const { return bOpen; }
	UFUNCTION(BlueprintPure, Category = "IV") bool IsLocked() const { return bLocked; }
	const UBoxComponent* GetEscapeZone() const { return EscapeZone; }
	/** 只在本机：描出门上密码机的边。数字和电脑一样：0 不亮，1 蓝，2 绿。 */
	void SetKeypadOutline(int32 Color);
	UFUNCTION(BlueprintPure, Category = "IV") int32 GetCorrectDigits() const { return CorrectDigits; }

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual EIVInteractKey GetKey(const AIVCharacterBase& Character) const override { return EIVInteractKey::Hold; }
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;
	virtual void OnAllParticipantsLeft() override { PendingDigit = INDEX_NONE; }

protected:
	virtual void RefreshVisual() override;

private:
	UFUNCTION() void OnRep_State();
	UFUNCTION() void HandleEscapeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
	void Unlock();
	void Open();
	void TryEscape(AActor* Actor) const;

	/** 摆在门外侧，走进去即逃脱。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UBoxComponent> EscapeZone;

	/** 密码机是门模型的一部分，所以用一个同样大小、平时看不见的方块来描边。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> KeypadOutline;

	UPROPERTY(ReplicatedUsing = OnRep_State) bool bOpen = false;
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bLocked = false;
	UPROPERTY(ReplicatedUsing = OnRep_State) int32 CorrectDigits = 0;
	int32 PendingDigit = INDEX_NONE;
	/** 上次表现过的状态，避免重复播放音效。 */
	bool bWasOpen = false;
	bool bWasLocked = false;
	FTimerHandle LockTimer;
};
