#include "Core/IVPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractionComponent.h"
#include "Components/InputComponent.h"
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

void AIVPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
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

void AIVPlayerController::ClientRevealLocation_Implementation(FVector Location, float Seconds, EIVRevealReason Reason)
{
	const double Now = GetWorld()->GetTimeSeconds();
	RevealMarkers.RemoveAll([Now](const FIVRevealMarker& Marker) { return Marker.EndTime < Now; });
	RevealMarkers.Add({ Location, Now + Seconds, Reason });
	OnLocationRevealed(Location, Seconds, Reason);
}
