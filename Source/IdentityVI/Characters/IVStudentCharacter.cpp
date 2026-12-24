#include "Characters/IVStudentCharacter.h"

#include "Abilities/IVAbility.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameMode.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

AIVStudentCharacter::AIVStudentCharacter()
{
	Status = CreateDefaultSubobject<UIVStudentStatusComponent>(TEXT("Status"));
	Noise = CreateDefaultSubobject<UIVNoiseComponent>(TEXT("Noise"));
	Interactable = CreateDefaultSubobject<UIVInteractableComponent>(TEXT("Interactable"));
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
}

void AIVStudentCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Status->OnStateChanged.AddUniqueDynamic(this, &AIVStudentCharacter::HandleStateChanged);}

void AIVStudentCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (const TSubclassOf<UIVAbility> AbilityClass = GetRoleData().AbilityClass)
	{
		Abilities->SetAbilities({ AbilityClass });
	}
}

bool AIVStudentCharacter::CanAct() const
{
	return Super::CanAct() && Status->IsActive();
}

const UIVStudentRoleData& AIVStudentCharacter::GetRoleData() const
{
	const AIVPlayerState* State = GetPlayerState<AIVPlayerState>();
	const EIVStudentRole Wanted = State ? State->GetStudentRole() : EIVStudentRole::None;
	for (const UIVStudentRoleData* Data : Roles)
	{
		if (Data && Data->StudentRole == Wanted)
		{
			return *Data;
		}
	}
	return *GetDefault<UIVStudentRoleData>();
}

float AIVStudentCharacter::GetBaseSpeed() const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	switch (Status->GetState())
	{
	case EIVStudentState::Healthy:
	case EIVStudentState::Warned: return Config.StudentRunSpeed;
	case EIVStudentState::Downed: return Config.StudentCrawlSpeed;
	default: return 0.f;
	}
}

bool AIVStudentCharacter::CanInteract(const AIVCharacterBase& Character) const
{
	const EIVStudentState State = Status->GetState();
	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		return State == EIVStudentState::Downed && !Teacher->GetCarriedStudent();
	}
	return State == EIVStudentState::Warned || State == EIVStudentState::Downed;
}

float AIVStudentCharacter::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return Character.IsA<AIVTeacherCharacter>() ? 0.f : UIVMatchConfig::Get(this).HealSeconds;
}

float AIVStudentCharacter::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const AIVStudentCharacter* Helper = Cast<AIVStudentCharacter>(&Character);
	return Helper ? Helper->GetRoleData().SupportRate : 1.f;
}

void AIVStudentCharacter::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	if (AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(Participants[0]))
	{
		Teacher->PickUp(*this);
	}
	else
	{
		Status->TrySetState(Status->GetState() == EIVStudentState::Downed ? EIVStudentState::Warned : EIVStudentState::Healthy);
	}
}

void AIVStudentCharacter::HandleStateChanged(EIVStudentState OldState, EIVStudentState NewState)
{
	// 这部分在服务器和所有客户端执行，保证移动预测一致
	const bool bHeld = NewState == EIVStudentState::Carried || NewState == EIVStudentState::Detained;
	const bool bFinal = IV::IsFinalState(NewState);
	GetCapsuleComponent()->SetCollisionEnabled(bHeld || bFinal ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	if (bHeld || bFinal)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
	else if (GetCharacterMovement()->MovementMode == MOVE_None)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	RecalculateSpeed();

	// 先通知蓝图：服务器处理可能立刻引发下一次状态改变（例如全员倒地 → 淘汰）
	OnStudentStateChanged(OldState, NewState);
	if (HasAuthority())
	{
		HandleStateChangedOnServer(OldState, NewState);
	}
}

void AIVStudentCharacter::HandleStateChangedOnServer(EIVStudentState OldState, EIVStudentState NewState)
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (!IV::IsActiveState(NewState))
	{
		Interaction->StopInteraction();
	}
	// 状态变了，正在进行的治疗不再成立；进度也不能带到下一个状态
	Interactable->RemoveAllParticipants();
	Interactable->ResetProgress();

	if (OldState == EIVStudentState::Healthy && NewState == EIVStudentState::Warned)
	{
		ApplySpeedModifier(Config.HitBoostMultiplier, Config.HitBoostSeconds);
	}
	if (OldState == EIVStudentState::Detained && NewState == EIVStudentState::Warned)
	{
		Status->SetInvulnerableFor(Config.RescueInvulnerableSeconds);
	}
	if (IV::IsFinalState(NewState))
	{
		SetActorHiddenInGame(true);	// TODO(M5)：切换到观战队友
	}

	if (AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
	{
		GameMode->HandleStudentStateChanged(this, NewState);
	}
}
