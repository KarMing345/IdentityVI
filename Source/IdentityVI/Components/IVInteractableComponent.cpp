#include "Components/IVInteractableComponent.h"

#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractionComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UIVInteractableComponent::UIVInteractableComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVInteractableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIVInteractableComponent, ReplicatedProgress);
}

void UIVInteractableComponent::BeginPlay()
{
	Super::BeginPlay();
	checkf(GetRules(), TEXT("%s must implement IIVInteractionRules"), *GetOwner()->GetName());
	if (UIVInteractionRegistry* Registry = GetWorld()->GetSubsystem<UIVInteractionRegistry>())
	{
		Registry->Items.Add(this);
	}
}

void UIVInteractableComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveAllParticipants();
	if (UIVInteractionRegistry* Registry = GetWorld()->GetSubsystem<UIVInteractionRegistry>())
	{
		Registry->Items.RemoveSwap(this);
	}
	Super::EndPlay(EndPlayReason);
}

const IIVInteractionRules* UIVInteractableComponent::GetRules() const
{
	return Cast<IIVInteractionRules>(GetOwner());
}

IIVInteractionRules* UIVInteractableComponent::GetRules()
{
	return Cast<IIVInteractionRules>(GetOwner());
}

bool UIVInteractableComponent::CanInteract(const AIVCharacterBase& Character) const
{
	return GetOwner() != &Character && Character.CanAct() && IsInRange(Character) && GetRules()->CanInteract(Character);
}

bool UIVInteractableComponent::IsInRange(const AIVCharacterBase& Character) const
{
	return FVector::DistSquared(Character.GetActorLocation(), GetOwner()->GetActorLocation()) <= FMath::Square(static_cast<double>(InteractRange));
}

bool UIVInteractableComponent::HasLineOfSight(const AIVCharacterBase& Character) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IVInteractSight), false, &Character);
	Params.AddIgnoredActor(GetOwner());
	// 场景物件的原点在地面，抬高一点以免射线打到地板
	const FVector Target = GetOwner()->GetActorLocation() + FVector(0.0, 0.0, 50.0);
	return !GetWorld()->LineTraceTestByChannel(Character.GetPawnViewLocation(), Target, ECC_Visibility, Params);
}

bool UIVInteractableComponent::TryBegin(AIVCharacterBase& Character)
{
	check(GetOwner()->HasAuthority());
	if (Participants.Contains(&Character))
	{
		return true;
	}
	if (!CanInteract(Character) || !HasLineOfSight(Character))
	{
		return false;
	}
	if (GetRules()->GetInteractSeconds(Character) <= 0.f)
	{
		GetRules()->OnInteractCompleted({ &Character });
		return false;
	}
	if (Participants.Num() >= MaxParticipants)
	{
		return false;
	}
	Participants.Add(&Character);
	if (!GetWorld()->GetTimerManager().IsTimerActive(TickTimer))
	{
		GetWorld()->GetTimerManager().SetTimer(TickTimer, this, &UIVInteractableComponent::TickInteraction, TickInterval, true);
	}
	return true;
}

void UIVInteractableComponent::RemoveParticipant(AIVCharacterBase& Character)
{
	if (Participants.Remove(&Character) > 0)
	{
		Character.GetInteraction()->NotifyRemovedFrom(this);
		HandleParticipantsChanged();
	}
}

void UIVInteractableComponent::RemoveAllParticipants()
{
	if (Participants.IsEmpty())
	{
		return;
	}
	const TArray<TObjectPtr<AIVCharacterBase>> Removed = MoveTemp(Participants);
	Participants.Reset();
	for (AIVCharacterBase* Character : Removed)
	{
		if (IsValid(Character))
		{
			Character->GetInteraction()->NotifyRemovedFrom(this);
		}
	}
	HandleParticipantsChanged();
}

void UIVInteractableComponent::HandleParticipantsChanged()
{
	if (Participants.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(TickTimer);
		if (!bKeepProgress)
		{
			SetProgress(0.f);
		}
		GetRules()->OnAllParticipantsLeft();
	}
}

void UIVInteractableComponent::ResetProgress()
{
	SetProgress(0.f);
}

void UIVInteractableComponent::AddProgress(float Delta, float Max)
{
	SetProgress(FMath::Min(Progress + Delta, Max));
}

void UIVInteractableComponent::SetProgress(float InProgress)
{
	Progress = FMath::Clamp(InProgress, 0.f, 1.f);
	ReplicatedProgress = static_cast<uint8>(FMath::RoundToInt(Progress * 255.f));
}

void UIVInteractableComponent::TickInteraction()
{
	// 每次都重新验证：走远、被击中、目标状态改变都会自动中断
	const TArray<TObjectPtr<AIVCharacterBase>> Current = Participants;
	for (AIVCharacterBase* Character : Current)
	{
		if (!IsValid(Character))
		{
			Participants.Remove(Character);
			HandleParticipantsChanged();
		}
		else if (!CanInteract(*Character) || (GetKey(*Character) == EIVInteractKey::Hold && Character->GetInteraction()->HasMovedSinceStart()))
		{
			RemoveParticipant(*Character);
		}
	}

	float Gain = 0.f;
	for (const AIVCharacterBase* Character : Participants)
	{
		Gain += GetRules()->GetWorkRate(*Character, Participants.Num()) * TickInterval / GetRules()->GetInteractSeconds(*Character);
	}
	if (Gain <= 0.f)
	{
		return;
	}
	SetProgress(Progress + Gain);
	if (Progress < 1.f)
	{
		return;
	}

	TArray<AIVCharacterBase*> Finished;
	for (AIVCharacterBase* Character : Participants)
	{
		Finished.Add(Character);
	}
	SetProgress(0.f);
	if (!bKeepParticipantsOnComplete)
	{
		RemoveAllParticipants();
	}
	GetRules()->OnInteractCompleted(Finished);
}
