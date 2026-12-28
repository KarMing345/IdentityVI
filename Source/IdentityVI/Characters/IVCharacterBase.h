#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "IVCharacterBase.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UIVAbilityComponent;
class UIVInteractionComponent;
class USpringArmComponent;
struct FInputActionValue;

/** 临时移速倍率：冲刺、减速、硬直、眩晕都用它。新的会覆盖旧的。 */
USTRUCT()
struct FIVSpeedModifier
{
	GENERATED_BODY()

	UPROPERTY() float Multiplier = 1.f;
	UPROPERTY() double EndServerTime = 0.0;
	/** 只影响动作：被砸晕，而不是攻击硬直或开局等待。 */
	UPROPERTY() bool bDizzy = false;
};

UCLASS(Abstract)
class IDENTITYVI_API AIVCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	AIVCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PawnClientRestart() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** 现在能否交互、攻击、放技能。倍率为 0（硬直 / 眩晕）时不能。 */
	virtual bool CanAct() const;
	/** 被书车砸晕；所有客户端都知道。 */
	bool IsDizzy() const { return IsSpeedModifierActive() && SpeedModifier.bDizzy; }
	/** 被定住但没有晕：攻击后的硬直、开局等待。 */
	bool IsHeldStill() const { return IsSpeedModifierActive() && SpeedModifier.Multiplier <= 0.f && !SpeedModifier.bDizzy; }
	/** 技能放出时的动作，在每个客户端播放。 */
	virtual void PlayAbilityVisuals(uint8 Slot) const {}

	/** 仅服务器。倍率 0 = 定身。 */
	void ApplySpeedModifier(float Multiplier, float Seconds, bool bDizzy = false);
	/** 仅服务器：把角色移到障碍物另一侧，并在各客户端播放翻越动作。 */
	void VaultTo(const FVector& Destination);

	UIVInteractionComponent* GetInteraction() const { return Interaction; }
	UIVAbilityComponent* GetAbilities() const { return Abilities; }

protected:
	/** 不含临时倍率的基础移速，由子类按状态决定。 */
	virtual float GetBaseSpeed() const PURE_VIRTUAL(AIVCharacterBase::GetBaseSpeed, return 0.f;);

	/** 改移速的唯一入口。服务器和客户端都用复制来的状态推算，结果一致。 */
	void RecalculateSpeed();

	virtual void OnAttackPressed() {}
	double GetServerTime() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVInteractionComponent> Interaction;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVAbilityComponent> Abilities;

	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TArray<TObjectPtr<UInputMappingContext>> InputMappings;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> LookAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> MouseLookAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> CrouchAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> InteractAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> AttackAction;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> Ability1Action;
	UPROPERTY(EditDefaultsOnly, Category = "IV|Input") TObjectPtr<UInputAction> Ability2Action;

private:
	UFUNCTION() void OnRep_SpeedModifier();
	bool IsSpeedModifierActive() const;
	UFUNCTION(NetMulticast, Reliable) void MulticastVaulted(FVector From, FVector To);
	void TickVaultVisual(float DeltaSeconds);

	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void CrouchPressed();
	void CrouchReleased();
	void InteractPressed();
	void InteractReleased();
	void AttackPressed();
	void AbilityPressed(uint8 Slot);

	/** 按下 E 时旁边还没有目标：在这之前碰到柜台或书车仍然算数。 */
	double EarlyPressUntil = 0.0;

	UPROPERTY(ReplicatedUsing = OnRep_SpeedModifier) FIVSpeedModifier SpeedModifier;
	FTimerHandle SpeedModifierTimer;

	/** 规则上是瞬间到达对面，画面上让模型从原处跃过去。 */
	FVector VaultOffset = FVector::ZeroVector;
	float VaultTime = -1.f;
};
