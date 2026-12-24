#include "UI/IVUIHUD.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "UI/IVLobbyWidget.h"
#include "UI/IVMainMenuWidget.h"

void AIVUIHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		Widget = CreateWidget<UUserWidget>(PlayerOwner, WidgetClass);
		Widget->AddToViewport();
		PlayerOwner->SetInputMode(FInputModeUIOnly());
		PlayerOwner->SetShowMouseCursor(true);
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
