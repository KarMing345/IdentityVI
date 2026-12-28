#include "Interactables/IVDetentionChair.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVDetentionChair::AIVDetentionChair()
{
	SeatPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SeatPoint"));
	SeatPoint->SetupAttachment(SceneRoot);
	SeatPoint->SetRelativeLocation(FVector(4.0, 0.0, 145.0));	// 罚站在椅子上
	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(SceneRoot);
	ExitPoint->SetRelativeLocation(FVector(120.0, 0.0, 100.0));
}

void AIVDetentionChair::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVDetentionChair, Occupant);
	DOREPLIFETIME(AIVDetentionChair, bUsedUp);
}

bool AIVDetentionChair::CanInteract(const AIVCharacterBase& Character) const
{
	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		return IsFree() && Teacher->GetCarriedStudent();
	}
	return Occupant && Occupant != &Character && Occupant->GetStatus()->GetState() == EIVStudentState::Detained;
}

float AIVDetentionChair::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return Character.IsA<AIVTeacherCharacter>() ? 0.f : UIVMatchConfig::Get(this).RescueSeconds;
}

float AIVDetentionChair::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const AIVStudentCharacter* Rescuer = Cast<AIVStudentCharacter>(&Character);
	return Rescuer ? Rescuer->GetRoleData().SupportRate : 1.f;
}

void AIVDetentionChair::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	if (AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(Participants[0]))
	{
		if (AIVStudentCharacter* Student = Teacher->ReleaseCarried())
		{
			if (AIVPlayerState* State = Teacher->GetPlayerState<AIVPlayerState>())
			{
				++State->EditStats().Detentions;
			}
			Seat(*Student);
		}
		return;
	}
	if (Occupant && Occupant->GetStatus()->TrySetState(EIVStudentState::Warned))
	{
		if (AIVPlayerState* State = Participants[0]->GetPlayerState<AIVPlayerState>())
		{
			++State->EditStats().Rescues;
		}
	}
}

void AIVDetentionChair::Seat(AIVStudentCharacter& Student)
{
	// 先登记再改状态：改状态可能立刻触发淘汰，椅子必须已经在监听
	Occupant = &Student;
	Student.GetStatus()->OnStateChanged.AddUniqueDynamic(this, &AIVDetentionChair::HandleOccupantStateChanged);
	Student.OnDestroyed.AddUniqueDynamic(this, &AIVDetentionChair::HandleOccupantDestroyed);
	Student.AttachToComponent(SeatPoint, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	if (APlayerController* Player = Student.GetController<APlayerController>())
	{
		// 镜头放在椅子前面的空地，不会贴着墙
		const FVector ToChair = GetActorLocation() - ExitPoint->GetComponentLocation();
		Player->ClientSetRotation(FRotator(-12.0, ToChair.Rotation().Yaw, 0.0));
	}
	GetWorldTimerManager().SetTimer(TickTimer, this, &AIVDetentionChair::TickDetention, TickInterval, true);
	OnRep_Occupant();

	Student.GetStatus()->TrySetState(EIVStudentState::Detained);
	if (Occupant == &Student)
	{
		Student.GetStatus()->BeginDetention();
	}
}

void AIVDetentionChair::HandleOccupantStateChanged(EIVStudentState OldState, EIVStudentState NewState)
{
	if (NewState == EIVStudentState::Eliminated)
	{
		// 晕倒后一直趴在这里，椅子不能再用
		bUsedUp = true;
		GetWorldTimerManager().ClearTimer(TickTimer);
		Interactable->RemoveAllParticipants();
	}
	else if (NewState != EIVStudentState::Detained)
	{
		Vacate();
	}
}

void AIVDetentionChair::HandleOccupantDestroyed(AActor* DestroyedActor)
{
	Vacate();
}

void AIVDetentionChair::Vacate()
{
	AIVStudentCharacter* Student = Occupant;
	Occupant = nullptr;
	GetWorldTimerManager().ClearTimer(TickTimer);
	Interactable->RemoveAllParticipants();
	if (IsValid(Student))
	{
		Student->GetStatus()->OnStateChanged.RemoveDynamic(this, &AIVDetentionChair::HandleOccupantStateChanged);
		Student->OnDestroyed.RemoveDynamic(this, &AIVDetentionChair::HandleOccupantDestroyed);
		Student->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Student->TeleportTo(ExitPoint->GetComponentLocation(), FRotator(0.0, GetActorRotation().Yaw, 0.0));
	}
	OnRep_Occupant();
}

void AIVDetentionChair::TickDetention()
{
	if (Occupant)
	{
		const float Scale = IsTeacherNear() ? UIVMatchConfig::Get(this).CampTimeScale : 1.f;
		Occupant->GetStatus()->AdvanceDetention(TickInterval * Scale);
	}
}

bool AIVDetentionChair::IsTeacherNear() const
{
	const TActorIterator<AIVTeacherCharacter> Teacher(GetWorld());
	return Teacher && GetDistanceTo(*Teacher) <= UIVMatchConfig::Get(this).CampRadius;
}

void AIVDetentionChair::OnRep_Occupant()
{
	OnVisualStateChanged();
	if (Occupant)
	{
		IVFeedback::PlayAt(*this, TEXT("Seat"), 3000.f);
	}
}
