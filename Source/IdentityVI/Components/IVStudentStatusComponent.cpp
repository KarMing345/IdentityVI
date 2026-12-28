#include "Components/IVStudentStatusComponent.h"

#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	constexpr float StruggleTick = 0.1f;
}

UIVStudentStatusComponent::UIVStudentStatusComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVStudentStatusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIVStudentStatusComponent, State);
	DOREPLIFETIME(UIVStudentStatusComponent, ReplicatedDetention);
	DOREPLIFETIME(UIVStudentStatusComponent, ReplicatedStruggle);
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
	case Carried:  return To == Warned || To == Detained || To == Downed;	// 最后的队友走了：放回地上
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
		DownedTime = GetWorld()->GetTimeSeconds();
		Timers.SetTimer(StateTimer, this, &UIVStudentStatusComponent::HandleTimeout, Config.DownedSeconds, false);
	}
	else if (NewState == EIVStudentState::Carried)
	{
		Timers.SetTimer(StateTimer, this, &UIVStudentStatusComponent::TickStruggle, StruggleTick, true);
		Struggle = 0.f;
		ReplicatedStruggle = 0;
		bHasTapped = false;
	}

	OnRep_State(OldState);
	return true;
}

void UIVStudentStatusComponent::HandleTimeout()
{
	TrySetState(EIVStudentState::Eliminated);	// 倒地太久
}

void UIVStudentStatusComponent::TickStruggle()
{
	AddStruggle(StruggleTick / UIVMatchConfig::Get(this).StruggleSeconds);
}

void UIVStudentStatusComponent::ServerStruggle_Implementation(bool bRight)
{
	constexpr double MinTapSeconds = 0.06;	// 手按不了这么快，是连点程序
	const double Now = GetWorld()->GetTimeSeconds();
	if (State != EIVStudentState::Carried || (bHasTapped && bRight == bLastRight) || Now - LastTapTime < MinTapSeconds)
	{
		return;
	}
	bHasTapped = true;
	bLastRight = bRight;
	LastTapTime = Now;
	AddStruggle(UIVMatchConfig::Get(this).StruggleTapGain);
}

void UIVStudentStatusComponent::AddStruggle(float Amount)
{
	Struggle = FMath::Min(Struggle + Amount, 1.f);
	ReplicatedStruggle = static_cast<uint8>(FMath::RoundToInt(Struggle * 255.f));
	if (Struggle >= 1.f)
	{
		TrySetState(EIVStudentState::Warned);
	}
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
