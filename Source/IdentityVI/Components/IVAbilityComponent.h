#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IVAbilityComponent.generated.h"

class UIVAbility;

UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVAbilityComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 由输入调用。 */
	UFUNCTION(Server, Reliable) void ServerActivate(uint8 Slot);

	UFUNCTION(BlueprintPure, Category = "IV") float GetCooldownRemaining(int32 Slot) const;
	/** 只有本人和服务器有内容。 */
	const TArray<TSubclassOf<UIVAbility>>& GetAbilityClasses() const { return Abilities; }

	/** 仅服务器：职业技能在生成角色后设置。 */
	void SetAbilities(const TArray<TSubclassOf<UIVAbility>>& InAbilities);

private:
	/** 只播动作；丢了也不影响技能效果。 */
	UFUNCTION(NetMulticast, Unreliable) void MulticastActivated(uint8 Slot);
	double GetServerTime() const;

	UPROPERTY(EditDefaultsOnly, Replicated, Category = "IV") TArray<TSubclassOf<UIVAbility>> Abilities;
	UPROPERTY(Replicated) TArray<double> CooldownEndTimes;
};
