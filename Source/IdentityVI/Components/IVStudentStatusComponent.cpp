#include "Components/IVStudentStatusComponent.h"

#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UIVStudentStatusComponent::UIVStudentStatusComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVStudentStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIVStudentStatusComponent, State);
	DOREPLIFETIME(UIVStudentStatusComponent, ReplicatedDetention);
}

bool UIVStudentStatusComponent::IsTransitionAllowed(EIVStudentState From, EIVStudentState To)
{
	using enum EIVStudentState;
	if (IV::IsFinalState(From) || From == To)
	{
		return false;
	}
	if (To == Eliminated)
	{
		return true;	// 闭馆、掉线、全员无法行动时，任何状态都可能淘汰
	}
	switch (From)
	{
	case Healthy:  return To == Warned || To == Escaped;
	case Warned:   return To == Healthy || To == Downed || To == Escaped;
	case Downed:   return To == Warned || To == Carried;
	case Carried:  return To == Warned || To == Detained;
	case Detained: return To == Warned;
	default:       return false;
	}
}

bool UIVStudentStatusComponent::TrySetState(EIVStudentState NewState)
{
	check(GetOwner()->HasAuthority());
	if (!IsTransitionAllowed(State, NewState))
	{
		return false;
	}

	const EIVStudentState OldState = State;
	State = NewState;

	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.ClearTimer(StateTimer);
	if (NewState == EIVStudentState::Downed)
	{
		Timers.SetTimer(StateTimer, this, &UIVStudentStatusComponent::HandleTimeout, Config.DownedSeconds, false);
	}
	else if (NewState == EIVStudentState::Carried)
	{
		Timers.SetTimer(StateTimer, this, &UIVStudentStatusComponent::HandleTimeout, Config.StruggleSeconds, false);
	}

	OnRep_State(OldState);
	return true;
}

void UIVStudentStatusComponent::HandleTimeout()
{
	// 倒地太久 → 淘汰；押送太久 → 挣脱
	TrySetState(State == EIVStudentState::Carried ? EIVStudentState::Warned : EIVStudentState::Eliminated);
}

bool UIVStudentStatusComponent::ApplyHit()
{
	if (!IsActive() || GetWorld()->GetTimeSeconds() < InvulnerableUntil)
	{
		return false;
	}
	return TrySetState(State == EIVStudentState::Healthy ? EIVStudentState::Warned : EIVStudentState::Downed);
}

void UIVStudentStatusComponent::BeginDetention()
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	++DetentionCount;
	const bool bOutOfChances = DetentionCount > 2 || (DetentionCount == 2 && DetainedSeconds >= Config.DetentionHalfSeconds);
	if (bOutOfChances)
	{
		TrySetState(EIVStudentState::Eliminated);
	}
	else if (DetentionCount == 2)
	{
		SetDetentionSeconds(Config.DetentionHalfSeconds);
	}
}

void UIVStudentStatusComponent::AdvanceDetention(float Seconds)
{
	if (State != EIVStudentState::Detained)
	{
		return;
	}
	SetDetentionSeconds(DetainedSeconds + Seconds);
	if (DetainedSeconds >= UIVMatchConfig::Get(this).DetentionSeconds)
	{
		TrySetState(EIVStudentState::Eliminated);
	}
}

void UIVStudentStatusComponent::SetDetentionSeconds(float Seconds)
{
	DetainedSeconds = Seconds;
	const float Ratio = FMath::Clamp(Seconds / UIVMatchConfig::Get(this).DetentionSeconds, 0.f, 1.f);
	ReplicatedDetention = static_cast<uint8>(FMath::RoundToInt(Ratio * 255.f));
}

void UIVStudentStatusComponent::SetInvulnerableFor(float Seconds)
{
	InvulnerableUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

void UIVStudentStatusComponent::OnRep_State(EIVStudentState OldState)
{
	OnStateChanged.Broadcast(OldState, State);
}
