#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IVAbilityComponent.generated.h"

class AIVStudentCharacter;
class UIVAbility;

UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVAbilityComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 由输入调用。Wanted = 本地瞄准到的学生，可以为空；服务器会重新检查。 */
	UFUNCTION(Server, Reliable) void ServerActivate(uint8 Slot, AIVStudentCharacter* Wanted);

	UFUNCTION(BlueprintPure, Category = "IV") float GetCooldownRemaining(int32 Slot) const;
	/** 只有本人和服务器有内容。 */
	const TArray<TSubclassOf<UIVAbility>>& GetAbilityClasses() const { return Abilities; }

	/** 仅服务器：职业技能在生成角色后设置。 */
	void SetAbilities(const TArray<TSubclassOf<UIVAbility>>& InAbilities);

private:
	/** 播动作和特效。 */
	UFUNCTION(NetMulticast, Reliable) void MulticastActivated(uint8 Slot, AIVStudentCharacter* Target);
	double GetServerTime() const;

	UPROPERTY(EditDefaultsOnly, Replicated, Category = "IV") TArray<TSubclassOf<UIVAbility>> Abilities;
	UPROPERTY(Replicated) TArray<double> CooldownEndTimes;
};
