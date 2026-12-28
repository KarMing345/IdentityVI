#include "Components/IVInteractionComponent.h"

#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractableComponent.h"
#include "Engine/World.h"
#include "Interactables/IVExitDoor.h"
#include "Net/UnrealNetwork.h"

UIVInteractionComponent::UIVInteractionComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVInteractionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIVInteractionComponent, ActiveTarget);
}

void UIVInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GetOwner()->HasAuthority())
	{
		StopInteraction();
	}
	Super::EndPlay(EndPlayReason);
}

AIVCharacterBase& UIVInteractionComponent::GetCharacter() const
{
	return *CastChecked<AIVCharacterBase>(GetOwner());
}

UIVInteractableComponent* UIVInteractionComponent::FindBestTarget() const
{
	const UIVInteractionRegistry* Registry = GetWorld()->GetSubsystem<UIVInteractionRegistry>();
	if (!Registry)
	{
		return nullptr;
	}
	const AIVCharacterBase& Character = GetCharacter();
	UIVInteractableComponent* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (UIVInteractableComponent* Item : Registry->Items)
	{
		if (!IsValid(Item) || !Item->CanInteract(Character))
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Character.GetActorLocation(), Item->GetOwner()->GetActorLocation());
		if (Distance < BestDistance && Item->HasLineOfSight(Character))
		{
			Best = Item;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UIVInteractionComponent::RequestStart()
{
	if (UIVInteractableComponent* Target = FindBestTarget())
	{
		ServerStart(Target);
	}
}

bool UIVInteractionComponent::TryStartTap()
{
	UIVInteractableComponent* Target = FindBestTarget();
	if (!Target || !Target->IsOnePress(GetCharacter()))
	{
		return false;
	}
	ServerStart(Target);
	return true;
}

void UIVInteractionComponent::RequestStop()
{
	ServerStop();
}

void UIVInteractionComponent::ServerStart_Implementation(UIVInteractableComponent* Target)
{
	// 目标由客户端提供，不可信；TryBegin 会重新检查距离、视线、状态和名额
	if (!IsValid(Target) || Target == ActiveTarget)
	{
		return;
	}
	StopInteraction();
	if (Target->TryBegin(GetCharacter()))
	{
		ActiveTarget = Target;
	}
}

void UIVInteractionComponent::ServerStop_Implementation()
{
	// 在服务器判断：快速点一下时，客户端可能还不知道自己已经开始了
	if (ActiveTarget && !ActiveTarget->IsTap())
	{
		StopInteraction();
	}
}

void UIVInteractionComponent::ServerSubmitDigit_Implementation(uint8 Digit)
{
	AIVExitDoor* Door = ActiveTarget ? Cast<AIVExitDoor>(ActiveTarget->GetOwner()) : nullptr;
	if (Door && Digit <= 9)
	{
		Door->SubmitDigit(Digit);
	}
}

void UIVInteractionComponent::StopInteraction()
{
	if (UIVInteractableComponent* Target = ActiveTarget)
	{
		ActiveTarget = nullptr;
		Target->RemoveParticipant(GetCharacter());
	}
}

void UIVInteractionComponent::NotifyRemovedFrom(const UIVInteractableComponent* Target)
{
	if (ActiveTarget == Target)
	{
		ActiveTarget = nullptr;
	}
}
