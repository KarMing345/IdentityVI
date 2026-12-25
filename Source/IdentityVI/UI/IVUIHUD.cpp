#include "UI/IVUIHUD.h"

#include "Blueprint/UserWidget.h"
#include "Camera/CameraActor.h"
#include "Core/IVSettings.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "UI/IVLobbyWidget.h"
#include "UI/IVMainMenuWidget.h"
#include "TimerManager.h"

void AIVUIHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		Widget = CreateWidget<UUserWidget>(PlayerOwner, WidgetClass);
		Widget->AddToViewport();
		PlayerOwner->SetInputMode(FInputModeUIOnly());
		PlayerOwner->SetShowMouseCursor(true);
		UIVSettings::Get().StartMap(GetWorld(), TEXT("Music"));
		// 服务器稍后会把没有角色的玩家的镜头重置，所以持续指向场景里的摄像机
		GetWorldTimerManager().SetTimer(CameraTimer, this, &AIVUIHUD::ShowSceneCamera, 0.25f, true, 0.f);
	}
}

void AIVUIHUD::ShowSceneCamera()
{
	for (ACameraActor* Camera : TActorRange<ACameraActor>(GetWorld()))
	{
		if (IsValid(PlayerOwner) && PlayerOwner->GetViewTarget() != Camera)
		{
			PlayerOwner->SetViewTarget(Camera);
		}
		return;
	}
}

void AIVUIHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Widget)
	{
		Widget->RemoveFromParent();
		// 无缝切换地图时 PlayerController 会保留，要把操作交还给游戏
		if (IsValid(PlayerOwner) && PlayerOwner->GetLocalPlayer())
		{
			PlayerOwner->SetInputMode(FInputModeGameOnly());
			PlayerOwner->SetShowMouseCursor(false);
		}
	}
	Super::EndPlay(EndPlayReason);
}

AIVMainMenuHUD::AIVMainMenuHUD()
{
	WidgetClass = UIVMainMenuWidget::StaticClass();
}

AIVLobbyHUD::AIVLobbyHUD()
{
	WidgetClass = UIVLobbyWidget::StaticClass();
}

AIVMainMenuGameMode::AIVMainMenuGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AIVMainMenuHUD::StaticClass();
}
