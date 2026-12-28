#include "Core/IVLobbyGameState.h"

#include "Core/IVPlayerState.h"
#include "Net/UnrealNetwork.h"

void AIVLobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVLobbyGameState, RequiredPlayers);
	DOREPLIFETIME(AIVLobbyGameState, MapIndex);
}

const AIVPlayerState* AIVLobbyGameState::FindOccupant(EIVTeam Team, EIVStudentRole StudentRole) const
{
	for (const APlayerState* Player : PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (State && State->GetTeam() == Team && (Team != EIVTeam::Student || State->GetStudentRole() == StudentRole))
		{
			return State;
		}
	}
	return nullptr;
}

FString AIVLobbyGameState::GetStartBlocker() const
{
	int32 Teachers = 0;
	int32 Unassigned = 0;
	int32 NotReady = 0;
	for (const APlayerState* Player : PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State)
		{
			continue;
		}
		Teachers += State->GetTeam() == EIVTeam::Teacher;
		Unassigned += State->GetTeam() == EIVTeam::None;
		NotReady += !State->IsReady();
	}

	if (PlayerArray.Num() < RequiredPlayers)
	{
		return FString::Printf(TEXT("Waiting for players (%d/%d)"), PlayerArray.Num(), RequiredPlayers);
	}
	if (PlayerArray.Num() > RequiredPlayers)
	{
		return FString::Printf(TEXT("Too many players for a %d-player match"), RequiredPlayers);
	}
	if (Teachers != 1)
	{
		return TEXT("Someone must be the teacher");
	}
	if (Unassigned > 0)
	{
		return TEXT("Everyone must pick a role");
	}
	if (NotReady > 0)
	{
		return FString::Printf(TEXT("%d player(s) not ready"), NotReady);
	}
	return FString();
}
