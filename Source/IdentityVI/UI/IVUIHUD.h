#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "IVUIHUD.generated.h"

class UUserWidget;

/** 整个画面都是菜单的地图用它：进场显示界面和鼠标，离场恢复游戏操作。 */
UCLASS(Abstract)
class AIVUIHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	UPROPERTY() TSubclassOf<UUserWidget> WidgetClass;
	UPROPERTY() TObjectPtr<UUserWidget> Widget;

private:
	void ShowSceneCamera();
	FTimerHandle CameraTimer;
};

UCLASS()
class AIVMainMenuHUD : public AIVUIHUD
{
	GENERATED_BODY()

public:
	AIVMainMenuHUD();
};

UCLASS()
class AIVLobbyHUD : public AIVUIHUD
{
	GENERATED_BODY()

public:
	AIVLobbyHUD();
};

/** 主菜单地图的 GameMode：没有角色，只有界面。 */
UCLASS()
class AIVMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIVMainMenuGameMode();
};
