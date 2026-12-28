#include "Characters/IVStudentCharacter.h"

#include "Abilities/IVAbility.h"
#include "Characters/IVEffectsComponent.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameMode.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVStudentCharacter::AIVStudentCharacter()
{
	Status = CreateDefaultSubobject<UIVStudentStatusComponent>(TEXT("Status"));
	Noise = CreateDefaultSubobject<UIVNoiseComponent>(TEXT("Noise"));
	Interactable = CreateDefaultSubobject<UIVInteractableComponent>(TEXT("Interactable"));
	Calibration = CreateDefaultSubobject<UIVCalibrationComponent>(TEXT("Calibration"));
	GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
}

void AIVStudentCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AIVStudentCharacter, BlockedVault, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AIVStudentCharacter, VaultBlockedUntil, COND_OwnerOnly);
	DOREPLIFETIME(AIVStudentCharacter, CollapseServerTime);
}

void AIVStudentCharacter::NoteVault(AActor* VaultPoint)
{
	VaultRepeatCount = LastVault == VaultPoint ? VaultRepeatCount + 1 : 1;
	LastVault = VaultPoint;
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (VaultRepeatCount >= Config.VaultRepeatLimit)
	{
		VaultRepeatCount = 0;
		BlockedVault = VaultPoint;
		VaultBlockedUntil = GetServerTime() + Config.VaultBlockSeconds;
	}
}

bool AIVStudentCharacter::IsVaultBlocked(const AActor* VaultPoint) const
{
	return BlockedVault == VaultPoint && GetServerTime() < VaultBlockedUntil;
}

void AIVStudentCharacter::TickSelfRecovery()
{
	// 要静止不动，而且没有队友正在扶
	constexpr double StillSpeedSquared = 10.0 * 10.0;
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (GetWorld()->GetGameState<AIVGameState>()->GetLastStudent() == this)
	{
		return;	// 没有人能来扶了
	}
	if (Interactable->GetNumParticipants() == 0 && Interactable->GetProgress() < Config.SelfRecoverMax && GetVelocity().SizeSquared2D() < StillSpeedSquared)
	{
		Interactable->AddProgress(Config.SelfRecoverMax * 0.1f / Config.SelfRecoverSeconds, Config.SelfRecoverMax);
	}
}

void AIVStudentCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	Status->OnStateChanged.AddUniqueDynamic(this, &AIVStudentCharacter::HandleStateChanged);
}

void AIVStudentCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickCollapse();
	if (!GetPlayerState())
	{
		return;	// 玩家离开了，人还趴在椅子上：保持原来的样子
	}

	// 职业随 PlayerState 复制，到达时间不定，所以每帧比对一次
	const UIVStudentRoleData& RoleData = GetRoleData();
	if (RoleData.StudentRole != ShownRole)
	{
		ShownRole = RoleData.StudentRole;
		if (USkeletalMesh* Look = RoleData.Mesh.LoadSynchronous())
		{
			GetMesh()->SetSkeletalMeshAsset(Look);
		}
	}
}

void AIVStudentCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (const TSubclassOf<UIVAbility> AbilityClass = GetRoleData().AbilityClass)
	{
		Abilities->SetAbilities({ AbilityClass });
	}
}

void AIVStudentCharacter::TickCollapse()
{
	const float Time = GetCollapseTime();
	if (Time < 0.f)
	{
		return;
	}
	// 时间和 moves.py 的 Collapse 对准；中途才看到的人（Time 一下跳很多）不用补播
	const auto Passed = [&](float Seconds) { return SeenCollapse < Seconds && Time >= Seconds && Time < Seconds + 0.4f; };
	if (Passed(1.5f))
	{
		IVFeedback::PlayAt(*this, TEXT("Swing"), 1200.f, 0.5f);
	}
	if (Passed(1.92f))
	{
		IVFeedback::PlayAt(*this, TEXT("Cart"), 1500.f, 0.6f);
		Effects->PlayThud(GetActorLocation() + GetActorForwardVector() * 38.0 - FVector(0.0, 0.0, 142.0));
	}
	if (Passed(2.6f))
	{
		IVFeedback::PlayAt(*this, TEXT("Seat"), 1500.f, 0.6f);
	}
	SeenCollapse = Time;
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
	return UIVStudentRoleData::GetBuiltIn(Wanted);
}

float AIVStudentCharacter::GetIntroSeconds() const
{
	return UIVMatchConfig::Get(this).StudentIntroSeconds;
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
		AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>();
		if (GameMode && GameMode->IsLastStudent(*this))
		{
			GameMode->StartFinisher(*Teacher, *this);
		}
		else
		{
			Teacher->PickUp(*this);
		}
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
	CameraBoom->bEnableCameraLag = !bHeld;	// 被搬到椅子上是瞬间的，镜头慢慢跟会先贴到脸上
	const bool bFinal = IV::IsFinalState(NewState);
	GetCapsuleComponent()->SetCollisionEnabled(bHeld || bFinal ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	if (bHeld || bFinal)
	{
		CancelManeuver();
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
	else if (GetCharacterMovement()->MovementMode == MOVE_None && !IsManeuvering())
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	RecalculateSpeed();

	PlayStateVisuals(OldState, NewState);
	// 先通知蓝图：服务器处理可能立刻引发下一次状态改变（例如全员倒地 → 淘汰）
	OnStudentStateChanged(OldState, NewState);
	if (HasAuthority())
	{
		HandleStateChangedOnServer(OldState, NewState);
	}
}

FName AIVStudentCharacter::GetMoveName(const TCHAR* Move) const
{
	const TCHAR* Prefix = ShownRole == EIVStudentRole::Scholar ? TEXT("Scholar_") : ShownRole == EIVStudentRole::Athlete ? TEXT("Athlete_") : ShownRole == EIVStudentRole::Monitor ? TEXT("Monitor_") : TEXT("");
	return FName(FString(Prefix) + Move);
}

void AIVStudentCharacter::PlayAbilityVisuals(uint8 Slot, AIVStudentCharacter* Target)
{
	Super::PlayAbilityVisuals(Slot, Target);
	IVFeedback::PlayAction(*this, GetMoveName(TEXT("Ability")));
}

void AIVStudentCharacter::PlayStateVisuals(EIVStudentState OldState, EIVStudentState NewState)
{
	switch (NewState)
	{
	case EIVStudentState::Healthy:
		if (OldState == EIVStudentState::Warned && !Interaction->GetActiveTarget())
		{
			IVFeedback::PlayAction(*this, TEXT("Cheer"));	// 刚治好；正在做别的事就不打断
		}
		break;
	case EIVStudentState::Warned:
		if (OldState == EIVStudentState::Healthy)
		{
			if (!IsManeuvering())	// 翻到一半被打中：继续翻完，不要突然站直
			{
				IVFeedback::PlayAction(*this, TEXT("Hit"));
			}
		}
		else
		{
			IVFeedback::PlayAction(*this, OldState == EIVStudentState::Downed ? TEXT("GetUp") : TEXT("Freed"));
		}
		break;
	case EIVStudentState::Downed:
		IVFeedback::PlayAction(*this, TEXT("Fall"), true);
		break;
	default:
		IVFeedback::StopAction(*this);
		break;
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
	// 倒地时进度要留着：自我恢复和队友的扶起累加在同一条进度上
	Interactable->bKeepProgress = NewState == EIVStudentState::Downed;
	if (NewState == EIVStudentState::Downed)
	{
		GetWorldTimerManager().SetTimer(RecoveryTimer, this, &AIVStudentCharacter::TickSelfRecovery, 0.1f, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(RecoveryTimer);
	}

	if (OldState == EIVStudentState::Healthy && NewState == EIVStudentState::Warned)
	{
		ApplySpeedModifier(Config.HitBoostMultiplier, Config.HitBoostSeconds, EIVSpeedReason::HitBoost);
	}
	if (OldState == EIVStudentState::Detained && NewState == EIVStudentState::Warned)
	{
		Status->SetInvulnerableFor(Config.RescueInvulnerableSeconds);
	}
	if (NewState == EIVStudentState::Eliminated && OldState == EIVStudentState::Detained)
	{
		CollapseServerTime = GetServerTime();	// 留在椅子旁边，直到对局结束
	}
	else if (IV::IsFinalState(NewState) && !IsInFinisher())
	{
		SetActorHiddenInGame(true);	// 观战由本人的 PlayerController 切换镜头
	}

	if (AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
	{
		GameMode->HandleStudentStateChanged(this, NewState);
	}
}
