#pragma once

#include "Components/IVInteractableComponent.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IVInteractable.generated.h"

class UStaticMeshComponent;

/** 场景可交互物的基类：模型 + 交互组件。规则由子类实现。 */
UCLASS(Abstract)
class IDENTITYVI_API AIVInteractable : public AActor, public IIVInteractionRules
{
	GENERATED_BODY()

public:
	AIVInteractable();

protected:
	/** 子类状态改变后调用，蓝图据此换模型、播音效。服务器与客户端都会触发。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnVisualStateChanged();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVInteractableComponent> Interactable;
};
