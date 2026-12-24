#include "Core/IVLobbyGameMode.h"

#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

AIVLobbyGameMode::AIVLobbyGameMode()
{
	bUseSeamlessTravel = true;
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AIVPlayerController::StaticClass();
	PlayerStateClass = AIVPlayerState::StaticClass();
}

void AIVLobbyGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && GetNumPlayers() >= NumPlayersRequired)
	{
		ErrorMessage = TEXT("RoomFull");
	}
}

void AIVLobbyGameMode::HandleChooseTeam(AIVPlayerController* Player, EIVTeam Team, EIVStudentRole StudentRole)
{
	AIVPlayerState* Chooser = Player ? Player->GetPlayerState<AIVPlayerState>() : nullptr;
	if (!Chooser || (Team == EIVTeam::Student && StudentRole == EIVStudentRole::None))
	{
		return;
	}

	for (const APlayerState* Other : GameState->PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Other);
		if (!State || State == Chooser || State->GetTeam() != Team)
		{
			continue;
		}
		const bool bTaken = Team == EIVTeam::Teacher || (Team == EIVTeam::Student && State->GetStudentRole() == StudentRole);
		if (bTaken)
		{
			return;
		}
	}

	Chooser->SetTeamAndRole(Team, StudentRole);
	Chooser->SetReady(false);
}

bool AIVLobbyGameMode::CanStartMatch() const
{
	// HandleChooseTeam 已保证老师唯一、职业不重复，这里只需数人数
	int32 Teachers = 0;
	int32 Students = 0;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State || !State->IsReady())
		{
			return false;
		}
		Teachers += State->GetTeam() == EIVTeam::Teacher;
		Students += State->GetTeam() == EIVTeam::Student;
	}
	return Teachers == 1 && Students == NumStudentsRequired;
}

bool AIVLobbyGameMode::TryStartMatch()
{
	return CanStartMatch() && GetWorld()->ServerTravel(MatchMapPath + TEXT("?listen"));
}
