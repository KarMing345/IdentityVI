#include "Core/IVGameState.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Data/IVMatchConfig.h"
#include "Net/UnrealNetwork.h"

void AIVGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVGameState, MatchConfig);
	DOREPLIFETIME(AIVGameState, Phase);
	DOREPLIFETIME(AIVGameState, Result);
	DOREPLIFETIME(AIVGameState, TerminalsCompleted);
	DOREPLIFETIME(AIVGameState, EscapedCount);
	DOREPLIFETIME(AIVGameState, MatchEndServerTime);
	DOREPLIFETIME(AIVGameState, BellEndServerTime);
	DOREPLIFETIME(AIVGameState, IntroStartServerTime);
	DOREPLIFETIME(AIVGameState, LastStudent);
	DOREPLIFETIME(AIVGameState, Finisher);
}

float AIVGameState::GetRemainingSeconds() const
{
	if (MatchEndServerTime <= 0.0 || Phase == EIVMatchPhase::Closing || Phase == EIVMatchPhase::Finished)
	{
		return 0.f;
	}
	return FMath::Max(0.f, static_cast<float>(MatchEndServerTime - GetServerWorldTimeSeconds()));
}

void AIVGameState::SetPhase(EIVMatchPhase InPhase)
{
	if (Phase != InPhase)
	{
		UE_LOG(LogIV, Log, TEXT("Phase: %s -> %s"), *UEnum::GetValueAsString(Phase), *UEnum::GetValueAsString(InPhase));
		Phase = InPhase;
		OnRep_MatchInfo();
	}
}

void AIVGameState::AddCompletedTerminal()
{
	++TerminalsCompleted;
	OnRep_MatchInfo();
}

void AIVGameState::AddEscaped()
{
	++EscapedCount;
	OnRep_MatchInfo();
}

void AIVGameState::SetResult(EIVMatchResult InResult)
{
	Result = InResult;
	OnRep_MatchInfo();
}

void AIVGameState::OnRep_MatchInfo()
{
	OnMatchInfoChanged.Broadcast();
}
