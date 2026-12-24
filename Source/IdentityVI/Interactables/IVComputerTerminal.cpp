#include "Interactables/IVComputerTerminal.h"

#include "Characters/IVStudentCharacter.h"
#include "Core/IVGameMode.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AIVComputerTerminal::AIVComputerTerminal()
{
	Interactable->MaxParticipants = 3;
	Interactable->bKeepProgress = true;
}

void AIVComputerTerminal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVComputerTerminal, bEnabled);
	DOREPLIFETIME(AIVComputerTerminal, bCompleted);
}

void AIVComputerTerminal::SetEnabledForMatch(bool bInEnabled)
{
	bEnabled = bInEnabled;
	OnRep_State();
}

void AIVComputerTerminal::OnRep_State()
{
	SetActorHiddenInGame(!bEnabled);
	SetActorEnableCollision(bEnabled);
	OnVisualStateChanged();
}

bool AIVComputerTerminal::CanInteract(const AIVCharacterBase& Character) const
{
	const AIVGameState* State = GetWorld()->GetGameState<AIVGameState>();
	return bEnabled && !bCompleted && State && State->IsPlayPhase() && Character.IsA<AIVStudentCharacter>();
}

float AIVComputerTerminal::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return UIVMatchConfig::Get(this).DecodeSeconds;
}

float AIVComputerTerminal::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const TArray<float>& Efficiency = UIVMatchConfig::Get(this).CoopEfficiency;
	const float Coop = Efficiency.IsEmpty() ? 1.f : Efficiency[FMath::Clamp(NumParticipants, 1, Efficiency.Num()) - 1];
	return Coop * CastChecked<AIVStudentCharacter>(&Character)->GetRoleData().DecodeRate;
}

void AIVComputerTerminal::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	bCompleted = true;
	OnRep_State();

	TArray<AIVPlayerState*> Contributors;
	for (const AIVCharacterBase* Character : Participants)
	{
		if (AIVPlayerState* State = Character->GetPlayerState<AIVPlayerState>())
		{
			Contributors.Add(State);
		}
	}
	if (AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
	{
		GameMode->HandleTerminalCompleted(this, Contributors);
	}
}
