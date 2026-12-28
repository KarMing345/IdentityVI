#include "Core/IVLobbyGameMode.h"

#include "Core/IVLobbyGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Dev/IVEditorPlay.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "UI/IVUIHUD.h"

AIVLobbyGameMode::AIVLobbyGameMode()
{
	bUseSeamlessTravel = true;
	DefaultPawnClass = nullptr;
	GameStateClass = AIVLobbyGameState::StaticClass();
	PlayerControllerClass = AIVPlayerController::StaticClass();
	PlayerStateClass = AIVPlayerState::StaticClass();
	HUDClass = AIVLobbyHUD::StaticClass();
}

void AIVLobbyGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// 从对局返回时，沿用上一局的人数和地图
	InitialMap = UGameplayStatics::GetIntOption(Options, IVMaps::Option, IVMaps::Default);
	const int32 Players = IVEditorPlay::PlayerCount(GetWorld());
	InitialRequiredPlayers = UGameplayStatics::GetIntOption(Options, TEXT("DevPlayers"), Players ? Players : AIVLobbyGameState::MaxPlayers);
}

void AIVLobbyGameMode::InitGameState()
{
	Super::InitGameState();
	GetLobbyState()->SetRequiredPlayers(InitialRequiredPlayers);
	GetLobbyState()->SetMapIndex(InitialMap);
}

AIVLobbyGameState* AIVLobbyGameMode::GetLobbyState() const
{
	return GetGameState<AIVLobbyGameState>();
}

void AIVLobbyGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty())
	{
		return;
	}
	if (bStarting)
	{
		ErrorMessage = TEXT("MatchInProgress");
	}
	else if (GetNumPlayers() >= AIVLobbyGameState::MaxPlayers)
	{
		ErrorMessage = TEXT("RoomFull");
	}
}

void AIVLobbyGameMode::HandleChooseTeam(AIVPlayerController* Player, EIVTeam Team, EIVStudentRole StudentRole)
{
	AIVPlayerState* Chooser = Player ? Player->GetPlayerState<AIVPlayerState>() : nullptr;
	if (!Chooser || bStarting || (Team == EIVTeam::Student && StudentRole == EIVStudentRole::None))
	{
		return;
	}
	const AIVPlayerState* Occupant = Team == EIVTeam::None ? nullptr : GetLobbyState()->FindOccupant(Team, StudentRole);
	if (!Occupant)
	{
		Chooser->SetTeamAndRole(Team, StudentRole);
		Chooser->SetReady(false);
	}
}

void AIVLobbyGameMode::HandleSetRequiredPlayers(int32 Count)
{
	if (!bStarting)
	{
		GetLobbyState()->SetRequiredPlayers(Count);
	}
}

void AIVLobbyGameMode::HandleSetMap(int32 Index)
{
	if (!bStarting)
	{
		GetLobbyState()->SetMapIndex(Index);
	}
}

bool AIVLobbyGameMode::TryStartMatch()
{
	const AIVLobbyGameState* Lobby = GetLobbyState();
	if (bStarting || !Lobby->GetStartBlocker().IsEmpty())
	{
		return false;
	}
	bStarting = GetWorld()->ServerTravel(FString::Printf(TEXT("%s?listen?FromLobby?DevPlayers=%d?%s=%d"),
		IVMaps::All[Lobby->GetMapIndex()].Path, Lobby->GetRequiredPlayers(), IVMaps::Option, Lobby->GetMapIndex()));
	return bStarting;
}
