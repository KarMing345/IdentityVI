#pragma once

#include "Characters/IVCharacterBase.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVTeacherCharacter.generated.h"

class AIVStudentCharacter;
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

	virtual void PlayAbilityVisuals(uint8 Slot) const override;

	/** 由输入调用：本地先播动作，再请求服务器判定。 */
	void RequestAttack();

	// ---- 仅服务器 ----
	void PickUp(AIVStudentCharacter& Student);
	/** 放下并返回学生，不改变学生状态；由椅子接手。 */
	AIVStudentCharacter* ReleaseCarried();
	void Stun(float Seconds);

protected:
	virtual float GetBaseSpeed() const override;
	virtual void OnAttackPressed() override { RequestAttack(); }

	/** 在所有客户端播放挥击动作。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnAttackStarted();
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnAttackLanded(AIVStudentCharacter* Victim);

	/** 抱起学生时的挂点；蓝图换成有该 Socket 的骨骼模型即可。 */
	UPROPERTY(EditDefaultsOnly, Category = "IV") FName CarrySocket = TEXT("CarrySocket");

private:
	UFUNCTION(Server, Reliable) void ServerAttack();
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackStarted();
	UFUNCTION(NetMulticast, Unreliable) void MulticastAttackLanded(AIVStudentCharacter* Victim);
	UFUNCTION() void OnRep_CarriedStudent();
	UFUNCTION() void HandleCarriedStateChanged(EIVStudentState OldState, EIVStudentState NewState);
	/** 被架子砸晕：三颗星星绕着头顶转，所有人都看得到。 */
	void TickStunStars(float DeltaSeconds);
	bool CanAttack() const;
	void PlayAttackVisuals();
	void ResolveAttack();
	AIVStudentCharacter* FindAttackVictim() const;

	UPROPERTY(ReplicatedUsing = OnRep_CarriedStudent) TObjectPtr<AIVStudentCharacter> CarriedStudent;
	/** 手里的记过簿。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> RecordBook;
	/** 攻击用的长木尺。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> Ruler;
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> StunRing;
	UPROPERTY(VisibleAnywhere, Category = "IV") TArray<TObjectPtr<UStaticMeshComponent>> StunStars;
	/** 0 = 看不见，1 = 完全出现。 */
	float StunShown = 0.f;
	bool bAttacking = false;
	FTimerHandle AttackTimer;

	double LastHitTime = -100.0;
};
