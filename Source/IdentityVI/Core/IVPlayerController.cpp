#include "Core/IVPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Core/IVLobbyGameMode.h"
#include "Core/IVPlayerState.h"
#include "Engine/World.h"
#include "UI/IVHUDWidget.h"

void AIVPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UIVHUDWidget>(this, HUDWidgetClass);
		HUDWidget->AddToViewport();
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

void AIVPlayerController::ClientRevealLocation_Implementation(FVector Location, float Seconds, EIVRevealReason Reason)
{
	OnLocationRevealed(Location, Seconds, Reason);
}
