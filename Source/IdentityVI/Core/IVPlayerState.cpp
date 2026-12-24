#include "Core/IVPlayerState.h"

#include "Net/UnrealNetwork.h"

void AIVPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVPlayerState, Team);
	DOREPLIFETIME(AIVPlayerState, StudentRole);
	DOREPLIFETIME(AIVPlayerState, bReady);
	DOREPLIFETIME(AIVPlayerState, StudentState);
	DOREPLIFETIME(AIVPlayerState, Stats);
	// 密码只发给本人，老师的客户端不会收到任何数字
	DOREPLIFETIME_CONDITION(AIVPlayerState, RevealedDigits, COND_OwnerOnly);
}

void AIVPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AIVPlayerState* Other = Cast<AIVPlayerState>(PlayerState))
	{
		// 只带走选择；准备状态、学生状态、统计每局重新开始
		Other->Team = Team;
		Other->StudentRole = StudentRole;
	}
}

void AIVPlayerState::SetTeamAndRole(EIVTeam InTeam, EIVStudentRole InRole)
{
	Team = InTeam;
	StudentRole = InTeam == EIVTeam::Student ? InRole : EIVStudentRole::None;
	OnRep_Info();
}

void AIVPlayerState::SetReady(bool bInReady)
{
	bReady = bInReady;
	OnRep_Info();
}

void AIVPlayerState::SetStudentState(EIVStudentState InState)
{
	StudentState = InState;
	OnRep_Info();
}

void AIVPlayerState::InitDigits(int32 Count)
{
	RevealedDigits.Init(INDEX_NONE, Count);
	OnRep_Info();
}

void AIVPlayerState::RevealDigit(int32 Index, int32 Digit)
{
	if (RevealedDigits.IsValidIndex(Index))
	{
		RevealedDigits[Index] = Digit;
		OnRep_Info();
	}
}

void AIVPlayerState::OnRep_Info()
{
	OnInfoChanged.Broadcast();
}
