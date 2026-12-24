#include "Characters/IVTeacherCharacter.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

void AIVTeacherCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVTeacherCharacter, CarriedStudent);
}

void AIVTeacherCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && EndPlayReason == EEndPlayReason::Destroyed)
	{
		if (AIVStudentCharacter* Student = ReleaseCarried())
		{
			Student->GetStatus()->TrySetState(EIVStudentState::Warned);
		}
	}
	Super::EndPlay(EndPlayReason);
}

float AIVTeacherCharacter::GetBaseSpeed() const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	return CarriedStudent ? Config.TeacherCarrySpeed : Config.TeacherSpeed;
}

bool AIVTeacherCharacter::CanAct() const
{
	return Super::CanAct() && !bAttacking;	// 挥击途中不能抱人、放技能
}

bool AIVTeacherCharacter::CanAttack() const
{
	return CanAct() && !CarriedStudent;
}

void AIVTeacherCharacter::OnAttackPressed()
{
	if (CanAttack())
	{
		if (!HasAuthority())
		{
			OnAttackStarted();	// 本地立刻播动作，不等服务器
		}
		ServerAttack();
	}
}

void AIVTeacherCharacter::ServerAttack_Implementation()
{
	if (!CanAttack())
	{
		return;
	}
	bAttacking = true;
	Interaction->StopInteraction();
	MulticastAttackStarted();
	GetWorldTimerManager().SetTimer(AttackTimer, this, &AIVTeacherCharacter::ResolveAttack, UIVMatchConfig::Get(this).AttackWindup, false);
}

void AIVTeacherCharacter::MulticastAttackStarted_Implementation()
{
	// 远端老师自己已经在 OnAttackPressed 播过
	if (HasAuthority() || !IsLocallyControlled())
	{
		OnAttackStarted();
	}
}

void AIVTeacherCharacter::MulticastAttackLanded_Implementation(AIVStudentCharacter* Victim)
{
	OnAttackLanded(Victim);
}

void AIVTeacherCharacter::ResolveAttack()
{
	bAttacking = false;
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	AIVStudentCharacter* Victim = FindAttackVictim();
	const bool bHit = Victim && Victim->GetStatus()->ApplyHit();
	if (bHit)
	{
		if (AIVPlayerState* State = GetPlayerState<AIVPlayerState>())
		{
			++State->EditStats().Hits;
		}
		MulticastAttackLanded(Victim);
	}
	ApplySpeedModifier(0.f, bHit ? Config.AttackHitRecovery : Config.AttackMissRecovery);
}

AIVStudentCharacter* AIVTeacherCharacter::FindAttackVictim() const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * (Config.AttackRange - Config.AttackRadius);

	TArray<FHitResult> Hits;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(IVTeacherAttack), false, this);
	GetWorld()->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(Config.AttackRadius), Params);
	for (const FHitResult& Hit : Hits)
	{
		AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Hit.GetActor());
		if (!Student || !Student->GetStatus()->IsActive())
		{
			continue;
		}
		// 不能隔着墙或书架打到人
		FCollisionQueryParams SightParams = Params;
		SightParams.AddIgnoredActor(Student);
		if (!GetWorld()->LineTraceTestByChannel(Start, Student->GetActorLocation(), ECC_Visibility, SightParams))
		{
			return Student;
		}
	}
	return nullptr;
}

void AIVTeacherCharacter::PickUp(AIVStudentCharacter& Student)
{
	if (CarriedStudent || !Student.GetStatus()->TrySetState(EIVStudentState::Carried))
	{
		return;
	}
	// TrySetState 可能触发"全员无法行动"而直接淘汰，此时不再抱起
	if (Student.GetStatus()->GetState() != EIVStudentState::Carried)
	{
		return;
	}
	CarriedStudent = &Student;
	Student.GetStatus()->OnStateChanged.AddUniqueDynamic(this, &AIVTeacherCharacter::HandleCarriedStateChanged);
	Student.AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, CarrySocket);
	OnRep_CarriedStudent();
}

AIVStudentCharacter* AIVTeacherCharacter::ReleaseCarried()
{
	AIVStudentCharacter* Student = CarriedStudent;
	CarriedStudent = nullptr;
	if (IsValid(Student))
	{
		Student->GetStatus()->OnStateChanged.RemoveDynamic(this, &AIVTeacherCharacter::HandleCarriedStateChanged);
		Student->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		// 放在老师面前并扶正，避免卡进老师的碰撞体
		const FVector Drop = GetActorLocation() + GetActorForwardVector() * 100.0;
		Student->TeleportTo(Drop, FRotator(0.0, GetActorRotation().Yaw, 0.0));
	}
	OnRep_CarriedStudent();
	return Student;
}

void AIVTeacherCharacter::HandleCarriedStateChanged(EIVStudentState OldState, EIVStudentState NewState)
{
	// 挣脱、掉线或闭馆：学生已不再是"被押送"，老师放手
	if (NewState != EIVStudentState::Carried)
	{
		ReleaseCarried();
	}
}

void AIVTeacherCharacter::Stun(float Seconds)
{
	if (AIVStudentCharacter* Student = ReleaseCarried())
	{
		Student->GetStatus()->TrySetState(EIVStudentState::Warned);
	}
	GetWorldTimerManager().ClearTimer(AttackTimer);
	bAttacking = false;
	Interaction->StopInteraction();
	ApplySpeedModifier(0.f, Seconds);
}

void AIVTeacherCharacter::OnRep_CarriedStudent()
{
	RecalculateSpeed();
}
