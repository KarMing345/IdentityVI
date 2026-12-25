#pragma once

#include "Components/IVInteractableComponent.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "IVInteractable.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/** 场景可交互物的基类：模型 + 交互组件。规则由子类实现。 */
UCLASS(Abstract)
class IDENTITYVI_API AIVInteractable : public AActor, public IIVInteractionRules
{
	GENERATED_BODY()

public:
	AIVInteractable();
	virtual void BeginPlay() override;

	UIVInteractableComponent* GetInteractable() const { return Interactable; }

protected:
	/** 按当前状态更新外观与碰撞。开场时和状态改变时都会调用，必须可以重复执行。 */
	virtual void RefreshVisual() {}

	/** 换成另一个状态的模型（倒下的书车、打开的门和通风口），或换回来。 */
	void SetAltVisual(bool bAlt);
	static void SetMaterialByName(UStaticMeshComponent& Component, FName MaterialName);

	/** 子类状态改变后调用，蓝图据此换模型、播音效。服务器与客户端都会触发。 */
	UFUNCTION(BlueprintImplementableEvent, Category = "IV") void OnVisualStateChanged();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UStaticMeshComponent> Mesh;
	/** 玩家看到的模型，没有碰撞。Mesh 只负责碰撞，游戏中看不见。 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UStaticMeshComponent> Visual;
	UPROPERTY(EditDefaultsOnly, Category = "IV") TObjectPtr<UStaticMesh> AltVisualMesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IV") TObjectPtr<UIVInteractableComponent> Interactable;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> DefaultVisualMesh;
};
