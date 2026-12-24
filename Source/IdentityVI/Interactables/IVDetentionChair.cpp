#include "Interactables/IVDetentionChair.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameMode.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVDetentionChair::AIVDetentionChair()
{
	AddPart(TEXT("Back"), FVector(-32.0, 0.0, 95.0), FVector(0.08, 0.7, 0.75), TEXT("Chair"));
	SeatPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SeatPoint"));
	SeatPoint->SetupAttachment(SceneRoot);
	SeatPoint->SetRelativeLocation(FVector(0.0, 0.0, 100.0));
	ExitPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ExitPoint"));
	ExitPoint->SetupAttachment(SceneRoot);
	ExitPoint->SetRelativeLocation(FVector(120.0, 0.0, 100.0));
}

void AIVDetentionChair::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVDetentionChair, Occupant);
}

bool AIVDetentionChair::CanInteract(const AIVCharacterBase& Character) const
{
	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		return !Occupant && Teacher->GetCarriedStudent();
	}
	return Occupant && Occupant != &Character;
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
	if (NewState != EIVStudentState::Detained)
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
		const float Scale = IsCampedByTeacher() ? UIVMatchConfig::Get(this).CampTimeScale : 1.f;
		Occupant->GetStatus()->AdvanceDetention(TickInterval * Scale);
	}
}

bool AIVDetentionChair::IsCampedByTeacher() const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	const AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>();
	const AIVTeacherCharacter* Teacher = GameMode ? GameMode->GetTeacher() : nullptr;
	if (!Teacher || GetDistanceTo(Teacher) > Config.CampRadius)
	{
		return false;
	}
	// 附近有其他学生时，老师留守是合理的，不减速
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		if (Student != Occupant && Student->GetStatus()->IsActive() && GetDistanceTo(Student) <= Config.CampStudentRadius)
		{
			return false;
		}
	}
	return true;
}

void AIVDetentionChair::OnRep_Occupant()
{
	OnVisualStateChanged();
	if (Occupant)
	{
		IVFeedback::PlayAt(*this, TEXT("Seat"), 3000.f);
	}
}
