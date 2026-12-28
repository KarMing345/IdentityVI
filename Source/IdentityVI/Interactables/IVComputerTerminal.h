#pragma once

#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVComputerTerminal.generated.h"

/** 电脑。地图放 9 台，GameMode 每局启用 4 台。对应哪一位密码只有服务器知道。 */
class UAudioComponent;
class UPointLightComponent;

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
	virtual EIVInteractKey GetKey(const AIVCharacterBase& Character) const override { return EIVInteractKey::Hold; }
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

protected:
	virtual void RefreshVisual() override;

private:
	UFUNCTION() void OnRep_State();

	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UStaticMeshComponent> Screen;
	/** 屏幕照在桌面和地上的光，颜色跟着状态变。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UPointLightComponent> ScreenLight;
	/** 学生在附近能听到的主机风扇声。 */
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<UAudioComponent> Fan;


	UPROPERTY(ReplicatedUsing = OnRep_State) bool bEnabled = false;
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bCompleted = false;
};
