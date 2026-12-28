#pragma once

#include "Characters/IVCharacterBase.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVTeacherCharacter.generated.h"

class AIVStudentCharacter;
class USpotLightComponent;
class UStaticMeshComponent;

UCLASS()
class IDENTITYVI_API AIVTeacherCharacter : public AIVCharacterBase
{
	GENERATED_BODY()

public:
	/** 刚打中人，正在擦戒尺。只用于动作。 */
	bool IsGloating() const;

	AIVTeacherCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool CanAct() const override;

	UFUNCTION(BlueprintPure, Category = "IV") AIVStudentCharacter* GetCarriedStudent() const { return CarriedStudent; }

	virtual void PlayAbilityVisuals(uint8 Slot, AIVStudentCharacter* Target) override;

	/** 由输入调用：点一下 = 普通攻击，按住蓄满再放开 = 蓄力攻击（打得稍远）。 */
	virtual void OnAttackPressed() override;
	virtual void OnAttackReleased() override;
	virtual void CancelAim() override;
	/** 本地先播动作，再请求服务器判定。 */
	void RequestAttack(bool bCharged = false);
	/** 高举着尺蓄力；所有客户端都知道。 */
	bool IsCharging() const { return bCharging; }
	/** 本人的蓄力 0–1；短按时一直是 0。 */
	float GetCharge() const;

	// ---- 仅服务器 ----
	void PickUp(AIVStudentCharacter& Student);
	/** 放下并返回学生，不改变学生状态；由椅子接手。 */
	AIVStudentCharacter* ReleaseCarried();
	void Stun(float Seconds);

protected:
	virtual float GetBaseSpeed() const override;
	virtual float GetIntroTurn(float Alpha) const override;
public:
	virtual float GetIntroSeconds() const override;
protected:

	/** 在所有客户端播放挥击动作。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnAttackStarted();
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnAttackLanded(AIVStudentCharacter* Victim);

	/** 抱起学生时的挂点；蓝图换成有该 Socket 的骨骼模型即可。 */
	UPROPERTY(EditDefaultsOnly, Category = "IV") FName CarrySocket = TEXT("CarrySocket");

private:
	UFUNCTION(Server, Reliable) void ServerAttack(bool bCharged);
	UFUNCTION(Server, Reliable) void ServerSetCharging(bool bInCharging);
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackStarted();
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackLanded(AIVStudentCharacter* Victim);
	UFUNCTION() void OnRep_CarriedStudent();
	UFUNCTION() void HandleCarriedStateChanged(EIVStudentState OldState, EIVStudentState NewState);
	/** 被架子砸晕：三颗星星绕着头顶转，所有人都看得到。 */
	void TickRedLight(float DeltaSeconds);
	double RedLightReach = 650.0;
	void TickStunStars(float DeltaSeconds);
	void TickCharge();
	void SetCharging(bool bInCharging);
	bool CanAttack() const;
	void PlayAttackVisuals();
	void ResolveAttack();
	AIVStudentCharacter* FindAttackVictim(float Range) const;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedStudent) TObjectPtr<AIVStudentCharacter> CarriedStudent;
	/** 手里的记过簿。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> RecordBook;
	/** 攻击用的长木尺。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> Ruler;
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> StunRing;
	UPROPERTY(VisibleAnywhere, Category = "IV") TArray<TObjectPtr<UStaticMeshComponent>> StunStars;
	/** 0 = 看不见，1 = 完全出现。 */
	float StunShown = 0.f;
	/** 面前的红光：跟着模型的朝向，墙会挡住，学生在转角前就看得到。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USpotLightComponent> RedLight;

	UPROPERTY(Replicated) bool bCharging = false;
	/** 本地：左键从什么时候开始按着；负数 = 没有按。 */
	double HoldTime = -1.0;
	/** 服务器：蓄力从什么时候开始。 */
	double ChargeStartTime = 0.0;
	bool bChargedSwing = false;
	bool bAttacking = false;
	FTimerHandle AttackTimer;

	double LastHitTime = -100.0;
};
