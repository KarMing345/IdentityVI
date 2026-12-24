#pragma once

#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVComputerTerminal.generated.h"

/** 电脑。地图放 9 台，GameMode 每局启用 5 台。对应哪一位密码只有服务器知道。 */
UCLASS()
class IDENTITYVI_API AIVComputerTerminal : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVComputerTerminal();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 仅服务器：未启用的电脑会隐藏并关闭碰撞。 */
	void SetEnabledForMatch(bool bInEnabled);

	UFUNCTION(BlueprintPure, Category = "IV") bool IsEnabledForMatch() const { return bEnabled; }
	UFUNCTION(BlueprintPure, Category = "IV") bool IsCompleted() const { return bCompleted; }

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UFUNCTION() void OnRep_State();

	UPROPERTY(ReplicatedUsing = OnRep_State) bool bEnabled = false;
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bCompleted = false;
	// TODO(M5)：校准小游戏
};
