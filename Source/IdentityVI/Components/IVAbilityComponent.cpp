#include "Components/IVAbilityComponent.h"

#include "Abilities/IVAbility.h"
#include "Characters/IVStudentCharacter.h"
#include "Core/IVGameState.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

UIVAbilityComponent::UIVAbilityComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVAbilityComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UIVAbilityComponent, Abilities, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UIVAbilityComponent, CooldownEndTimes, COND_OwnerOnly);
}

void UIVAbilityComponent::SetAbilities(const TArray<TSubclassOf<UIVAbility>>& InAbilities)
{
	Abilities = InAbilities;
	CooldownEndTimes.Reset();
}

void UIVAbilityComponent::ServerActivate_Implementation(uint8 Slot, AIVStudentCharacter* Wanted)
{
	AIVCharacterBase* Character = CastChecked<AIVCharacterBase>(GetOwner());
	if (!Abilities.IsValidIndex(Slot) || !Abilities[Slot] || !Character->CanAct() || GetCooldownRemaining(Slot) > 0.f)
	{
		return;
	}
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	if (!Match || !Match->IsPlayPhase())
	{
		return;
	}
	const UIVAbility* Ability = Abilities[Slot].GetDefaultObject();
	AIVStudentCharacter* Target = nullptr;
	if (Ability->NeedsTarget())
	{
		Target = IsValid(Wanted) && Ability->IsTargetAllowed(*Character, *Wanted) ? Wanted : Ability->FindTarget(*Character, false);
		if (!Target)
		{
			return;	// 没有选到人就不消耗 CD
		}
	}
	if (CooldownEndTimes.Num() < Abilities.Num())
	{
		CooldownEndTimes.SetNumZeroed(Abilities.Num());
	}
	CooldownEndTimes[Slot] = GetServerTime() + Ability->CooldownSeconds;
	MulticastActivated(Slot, Target);
	Ability->Activate(*Character, Target);
}

void UIVAbilityComponent::MulticastActivated_Implementation(uint8 Slot, AIVStudentCharacter* Target)
{
	CastChecked<AIVCharacterBase>(GetOwner())->PlayAbilityVisuals(Slot, Target);
}

float UIVAbilityComponent::GetCooldownRemaining(int32 Slot) const
{
	return CooldownEndTimes.IsValidIndex(Slot) ? FMath::Max(0.f, static_cast<float>(CooldownEndTimes[Slot] - GetServerTime())) : 0.f;
}

double UIVAbilityComponent::GetServerTime() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
}
