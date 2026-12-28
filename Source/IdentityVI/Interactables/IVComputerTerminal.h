#pragma once

#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVComputerTerminal.generated.h"

class UAudioComponent;
class UPointLightComponent;

/** 电脑。地图放 9 台，GameMode 每局启用 6 台，修好 4 台后剩下的自动关掉。 */
UCLASS()
class IDENTITYVI_API AIVComputerTerminal : public AIVInteractable
{
	GENERATED_BODY()

public:
	AIVComputerTerminal();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 仅服务器：未启用的电脑会隐藏并关闭碰撞。 */
	void SetEnabledForMatch(bool bInEnabled);

	/** 仅服务器：密码已经齐了，不用再修。正在修的人会停下来；已经修好的不变。 */
	void SwitchOff();

	/** 还算数的电脑（包括修好的）；关掉以后不再标在画面和地图上。 */
	UFUNCTION(BlueprintPure, Category = "IV") bool IsEnabledForMatch() const { return bEnabled && !bSwitchedOff; }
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
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bSwitchedOff = false;
	UPROPERTY(ReplicatedUsing = OnRep_State) bool bCompleted = false;
};
