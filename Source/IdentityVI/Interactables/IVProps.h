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
	Broken,
	/** 正在倒下，还没有挡路。 */
	Falling
};

/**
 * 书架车（板子）：学生推倒，老师踢坏；倒下后学生仍可翻过去，否则会把自己困住。
 * 本地 X 轴 = 通道方向。
 */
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
	virtual EIVInteractKey GetKey(const AIVCharacterBase& Character) const override;
	virtual bool IsTapInteraction() const override { return true; }
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION() void OnRep_CartState();
	/** 仅服务器：倒到地上的一刻，砸晕范围内的老师。 */
	void Land();

	/** 倒下后模型的位置（横挡通道）；站立位置就是模型的初始位置。 */
	UPROPERTY(EditAnywhere, Category = "IV") FTransform DroppedMeshTransform = FTransform(FRotator::ZeroRotator, FVector(0.0, 0.0, 50.0), FVector(0.6, 2.2, 1.0));

	/** 倒下时，在这个范围内的老师会被眩晕。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UBoxComponent> StunZone;
	UPROPERTY(ReplicatedUsing = OnRep_CartState) EIVCartState CartState = EIVCartState::Standing;
	/** 倒下的动画进行了几秒；落地后还会晃一下。 */
	float FallTime = 0.f;
	FTimerHandle LandTimer;
};

/** 翻越点：开在墙上或书架之间的柜台。学生翻过去，老师要绕路或慢慢翻。同一学生连翻同一处太多次会暂时封闭。 */
UCLASS()
class IDENTITYVI_API AIVVaultPoint : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVVaultPoint();

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual EIVInteractKey GetKey(const AIVCharacterBase& Character) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> SideA;
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> SideB;
};

/** 通风口：最后一名学生的逃生口。由 GameMode 打开，老师可以关上。 */
UCLASS()
class IDENTITYVI_API AIVVent : public AIVInteractable
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 仅服务器。 */
	void SetOpen(bool bInOpen);
	bool IsOpen() const { return bOpen; }
	/** 仅服务器：修好两台电脑后出现，这时还是关着的。 */
	void Appear();
	bool HasAppeared() const { return bAppeared; }

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

protected:
	virtual void RefreshVisual() override;

private:
	UFUNCTION() void OnRep_Open();

	UFUNCTION() void OnRep_Appeared() { RefreshVisual(); }

	UPROPERTY(ReplicatedUsing = OnRep_Open) bool bOpen = false;
	UPROPERTY(ReplicatedUsing = OnRep_Appeared) bool bAppeared = false;
};
