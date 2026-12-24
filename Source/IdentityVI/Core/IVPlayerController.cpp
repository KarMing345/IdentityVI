#include "Core/IVPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractionComponent.h"
#include "Components/InputComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVLobbyGameMode.h"
#include "Core/IVPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Online/IVSessionSubsystem.h"
#include "UI/IVHUDWidget.h"
#include "UI/IVLeaveWidget.h"

void AIVPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		// 用玩家在主菜单填的名字覆盖引擎生成的"电脑名-一长串编号"
		if (const UIVSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UIVSessionSubsystem>())
		{
			SetName(Sessions->GetPlayerName());
		}
	}
	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UIVHUDWidget>(this, HUDWidgetClass);
		HUDWidget->AddToViewport();
	}
}

void AIVPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AIVPlayerController::ToggleLeaveMenu);
	InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AIVPlayerController::ToggleLeaveMenu);
	for (const FKey& Key : { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine })
	{
		InputComponent->BindKey(Key, IE_Pressed, this, &AIVPlayerController::SubmitDigit);
	}
}

void AIVPlayerController::SubmitDigit(FKey Key)
{
	static const TArray<FKey> Digits = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	const int32 Digit = Digits.IndexOfByKey(Key);
	if (const AIVCharacterBase* OwnPawn = GetPawn<AIVCharacterBase>(); OwnPawn && Digit != INDEX_NONE)
	{
		OwnPawn->GetInteraction()->ServerSubmitDigit(static_cast<uint8>(Digit));
	}
}

void AIVPlayerController::ServerChooseTeam_Implementation(EIVTeam Team, EIVStudentRole StudentRole)
{
	if (AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>())
	{
		Lobby->HandleChooseTeam(this, Team, StudentRole);
	}
}

void AIVPlayerController::ServerSetReady_Implementation(bool bReady)
{
	AIVPlayerState* State = GetPlayerState<AIVPlayerState>();
	if (State && GetWorld()->GetAuthGameMode<AIVLobbyGameMode>())
	{
		State->SetReady(bReady && State->GetTeam() != EIVTeam::None);
	}
}

void AIVPlayerController::ServerStartMatch_Implementation()
{
	// Listen Server 上，房主就是服务器本机的 Controller
	AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>();
	if (Lobby && IsLocalController())
	{
		Lobby->TryStartMatch();
	}
}

void AIVPlayerController::ServerSetRequiredPlayers_Implementation(int32 Count)
{
	AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>();
	if (Lobby && IsLocalController())
	{
		Lobby->HandleSetRequiredPlayers(Count);
	}
}

void AIVPlayerController::ToggleLeaveMenu()
{
	if (LeaveWidget && LeaveWidget->IsInViewport())
	{
		LeaveWidget->Close();
		return;
	}
	if (GetWorld()->GetGameState<AIVGameState>())	// 只在对局里；大厅界面自己有离开按钮
	{
		LeaveWidget = CreateWidget<UIVLeaveWidget>(this, UIVLeaveWidget::StaticClass());
		LeaveWidget->Open();
	}
}

void AIVPlayerController::ClientRevealLocation_Implementation(FVector Location, float Seconds, EIVRevealReason Reason)
{
	const double Now = GetWorld()->GetTimeSeconds();
	RevealMarkers.RemoveAll([Now](const FIVRevealMarker& Marker) { return Marker.EndTime < Now; });
	RevealMarkers.Add({ Location, Now + Seconds, Reason });
	OnLocationRevealed(Location, Seconds, Reason);
}
