#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IVInteractionComponent.generated.h"

class AIVCharacterBase;
class UIVInteractableComponent;

/** 角色这一侧的交互：本地找目标，向服务器发出"开始 / 停止"请求。 */
UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVInteractionComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** 最近的可交互物，UI 用它显示提示；没有则为空。 */
	UFUNCTION(BlueprintCallable, Category = "IV") UIVInteractableComponent* FindBestTarget() const;
	/** 正在长按的目标；所有客户端都知道，用来播放动作。 */
	UFUNCTION(BlueprintPure, Category = "IV") UIVInteractableComponent* GetActiveTarget() const { return ActiveTarget; }

	/** 由输入调用。 */
	void RequestStart();
	void RequestStop();

	/** 站在门的键盘前时，由 UI 数字键调用。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV") void ServerSubmitDigit(uint8 Digit);

	// ---- 仅服务器 ----
	void StopInteraction();
	void NotifyRemovedFrom(const UIVInteractableComponent* Target);

private:
	UFUNCTION(Server, Reliable) void ServerStart(UIVInteractableComponent* Target);
	UFUNCTION(Server, Reliable) void ServerStop();
	AIVCharacterBase& GetCharacter() const;

	UPROPERTY(Replicated) TObjectPtr<UIVInteractableComponent> ActiveTarget;
};
