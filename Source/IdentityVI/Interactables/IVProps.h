#pragma once

#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVProps.generated.h"

class UBoxComponent;

UENUM(BlueprintType)
enum class EIVCartState : uint8
{
	Standing,
	Dropped,
	Broken
};

/** 书车（板子）：学生推倒，老师踢坏。 */
UCLASS()
class IDENTITYVI_API AIVBookCart : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVBookCart();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "IV") EIVCartState GetCartState() const { return CartState; }

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UFUNCTION() void OnRep_CartState();

	/** 倒下时，在这个范围内的老师会被眩晕。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UBoxComponent> StunZone;
	UPROPERTY(ReplicatedUsing = OnRep_CartState) EIVCartState CartState = EIVCartState::Standing;
};

/** 翻越点。M5 补上翻越位移、动画与连续翻越封闭；目前是把角色移到另一侧。 */
UCLASS()
class IDENTITYVI_API AIVVaultPoint : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVVaultPoint();

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> SideA;
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> SideB;
};

/** 通风口：最后一名学生的逃生口。由 GameMode 打开（M5）。 */
UCLASS()
class IDENTITYVI_API AIVVent : public AIVInteractable
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 仅服务器。 */
	void SetOpen(bool bInOpen);

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UFUNCTION() void OnRep_Open();

	UPROPERTY(ReplicatedUsing = OnRep_Open) bool bOpen = false;
};
