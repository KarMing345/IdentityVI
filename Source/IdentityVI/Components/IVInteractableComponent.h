#pragma once

#include "Components/ActorComponent.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/Interface.h"
#include "IVInteractableComponent.generated.h"

class AIVCharacterBase;
class UIVInteractableComponent;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UIVInteractionRules : public UInterface
{
	GENERATED_BODY()
};

/** 由可交互的 Actor 实现：谁可以交互、要多久、完成后发生什么。 */
class IDENTITYVI_API IIVInteractionRules
{
	GENERATED_BODY()

public:
	/** 客户端（显示提示）和服务器（验证）都会调用，只能依赖已复制的数据。 */
	virtual bool CanInteract(const AIVCharacterBase& Character) const PURE_VIRTUAL(IIVInteractionRules::CanInteract, return false;);

	/** 单人完成所需秒数；<= 0 表示按下立即完成。 */
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const PURE_VIRTUAL(IIVInteractionRules::GetInteractSeconds, return 0.f;);

	/** 按一次就会做完，不用一直按着；走开或被打断才会停。 */
	virtual bool IsTapInteraction() const { return false; }

	/** 这个角色用哪个按键。Hold 的东西松手或移动都会立刻中断。 */
	virtual EIVInteractKey GetKey(const AIVCharacterBase& Character) const { return EIVInteractKey::Use; }

	/** 该角色此刻的效率倍率；0 表示占着位置但没有进度。仅服务器。 */
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const { return 1.f; }

	/** 仅服务器。瞬间交互时 Participants 只有一人。 */
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) PURE_VIRTUAL(IIVInteractionRules::OnInteractCompleted, );

	/** 仅服务器。最后一名参与者离开（完成或中断）时调用。 */
	virtual void OnAllParticipantsLeft() {}
};

/** 登记世界里所有可交互物，让角色不用碰撞查询就能找到最近的一个。 */
UCLASS()
class IDENTITYVI_API UIVInteractionRegistry : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UPROPERTY() TArray<TObjectPtr<UIVInteractableComponent>> Items;
};

/**
 * 长按交互的唯一实现。电脑、门、椅子、书车、治疗队友都用它。
 * 拥有它的 Actor 必须实现 IIVInteractionRules。
 */
UCLASS(ClassGroup = (IV), meta = (BlueprintSpawnableComponent))
class IDENTITYVI_API UIVInteractableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVInteractableComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	bool CanInteract(const AIVCharacterBase& Character) const;
	bool IsInRange(const AIVCharacterBase& Character) const;
	bool IsTap() const { return GetRules()->IsTapInteraction(); }
	EIVInteractKey GetKey(const AIVCharacterBase& Character) const { return GetRules()->GetKey(Character); }
	/** 对这个角色来说按一次就够：按一次的动作，或按下立即完成。 */
	bool IsOnePress(const AIVCharacterBase& Character) const { return IsTap() || GetRules()->GetInteractSeconds(Character) <= 0.f; }
	bool HasLineOfSight(const AIVCharacterBase& Character) const;

	/** 0–1，所有客户端可读，用于进度条。 */
	UFUNCTION(BlueprintPure, Category = "IV") float GetProgress() const { return ReplicatedProgress / 255.f; }

	// ---- 仅服务器 ----
	/** 返回 true 表示角色成为参与者（长按中）；瞬间交互会直接完成并返回 false。 */
	bool TryBegin(AIVCharacterBase& Character);
	void RemoveParticipant(AIVCharacterBase& Character);
	void RemoveAllParticipants();
	void ResetProgress();
	/** 直接增减进度（校准、自我恢复）。不会越过 Max，完成仍由正常流程触发。 */
	void AddProgress(float Delta, float Max = 0.999f);
	int32 GetNumParticipants() const { return Participants.Num(); }

	UPROPERTY(EditAnywhere, Category = "IV") float InteractRange = 200.f;
	UPROPERTY(EditAnywhere, Category = "IV") int32 MaxParticipants = 1;
	/** 所有人离开后保留进度（电脑）。 */
	UPROPERTY(EditAnywhere, Category = "IV") bool bKeepProgress = false;
	/** 完成一次后参与者不离开（门的键盘要连续输入）。 */
	UPROPERTY(EditAnywhere, Category = "IV") bool bKeepParticipantsOnComplete = false;

private:
	const IIVInteractionRules* GetRules() const;
	IIVInteractionRules* GetRules();
	void TickInteraction();
	void SetProgress(float InProgress);
	void HandleParticipantsChanged();

	static constexpr float TickInterval = 0.1f;

	UPROPERTY(Replicated) uint8 ReplicatedProgress = 0;
	UPROPERTY() TArray<TObjectPtr<AIVCharacterBase>> Participants;
	float Progress = 0.f;
	FTimerHandle TickTimer;
};
