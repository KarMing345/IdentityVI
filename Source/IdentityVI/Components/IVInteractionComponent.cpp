#include "Components/IVInteractionComponent.h"

#include "Characters/IVCharacterBase.h"
#include "Components/IVInteractableComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interactables/IVExitDoor.h"
#include "Net/UnrealNetwork.h"

namespace
{
	bool Matches(const UIVInteractableComponent& Target, const AIVCharacterBase& Character, EIVInteractKey Key)
	{
		return Key == EIVInteractKey::Any || Target.GetKey(Character) == Key;
	}
}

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

UIVInteractableComponent* UIVInteractionComponent::FindBestTarget(EIVInteractKey Key) const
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
		if (!IsValid(Item) || !Matches(*Item, Character, Key) || !Item->CanInteract(Character))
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

void UIVInteractionComponent::RequestStart(EIVInteractKey Key)
{
	if (UIVInteractableComponent* Target = FindBestTarget(Key))
	{
		ServerStart(Target);
	}
}

bool UIVInteractionComponent::TryStartTap(EIVInteractKey Key)
{
	UIVInteractableComponent* Target = FindBestTarget(Key);
	if (!Target || !Target->IsOnePress(GetCharacter()))
	{
		return false;
	}
	ServerStart(Target);
	return true;
}

void UIVInteractionComponent::RequestStop(EIVInteractKey Key)
{
	ServerStop(Key);
}

void UIVInteractionComponent::UpdateHoldKey(bool bDown)
{
	if (!bDown)
	{
		if (HoldStep == EHoldStep::Working)
		{
			RequestStop(EIVInteractKey::Hold);
		}
		HoldStep = EHoldStep::Released;
		return;
	}
	constexpr double AnswerSeconds = 0.6;	// 超过这个时间服务器还没答应，就当作没开始
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bMoving = !GetCharacter().GetCharacterMovement()->GetCurrentAcceleration().IsNearlyZero();
	switch (HoldStep)
	{
	case EHoldStep::Released:
		HoldStep = EHoldStep::Waiting;
		break;
	case EHoldStep::Waiting:
		// 跑到电脑或门前就先按住也可以，停下来才开始
		if (!bMoving && GetCharacter().GetVelocity().SizeSquared2D() < FMath::Square(10.0) && FindBestTarget(EIVInteractKey::Hold))
		{
			RequestStart(EIVInteractKey::Hold);
			HoldStep = EHoldStep::Working;
			HoldRequestTime = Now;
		}
		break;
	case EHoldStep::Working:
		if (bMoving)
		{
			RequestStop(EIVInteractKey::Hold);
			HoldStep = EHoldStep::Broken;
		}
		else if (!ActiveTarget && Now - HoldRequestTime > AnswerSeconds)
		{
			HoldStep = EHoldStep::Broken;
		}
		break;
	default:
		break;
	}
}

bool UIVInteractionComponent::HasMovedSinceStart() const
{
	constexpr double Tolerance = 20.0;	// 停下来的最后一点滑行不算
	return FVector::DistSquared2D(GetCharacter().GetActorLocation(), StartLocation) > FMath::Square(Tolerance);
}

void UIVInteractionComponent::ServerStart_Implementation(UIVInteractableComponent* Target)
{
	// 目标由客户端提供，不可信；TryBegin 会重新检查距离、视线、状态和名额
	if (!IsValid(Target) || Target == ActiveTarget)
	{
		return;
	}
	StopInteraction();
	StartLocation = GetCharacter().GetActorLocation();
	if (Target->TryBegin(GetCharacter()))
	{
		ActiveTarget = Target;
	}
}

void UIVInteractionComponent::ServerStop_Implementation(EIVInteractKey Key)
{
	// 在服务器判断：快速点一下时，客户端可能还不知道自己已经开始了
	if (ActiveTarget && !ActiveTarget->IsTap() && Matches(*ActiveTarget, GetCharacter(), Key))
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
