#include "Characters/IVTeacherCharacter.h"

#include "Abilities/IVAbilities.h"
#include "Characters/IVStudentCharacter.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVTeacherCharacter::AIVTeacherCharacter()
{
	// 模型和握持角度在 BP_Teacher 里设置
	RecordBook = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RecordBook"));
	RecordBook->SetupAttachment(GetMesh(), TEXT("hand_l"));
	RecordBook->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ruler = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ruler"));
	Ruler->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Ruler->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AIVTeacherCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	Abilities->SetAbilities({ UIVAbility_RollCall::StaticClass(), UIVAbility_NoRunning::StaticClass() });
}

void AIVTeacherCharacter::PlayAttackVisuals()
{
	OnAttackStarted();
	IVFeedback::PlayAction(*this, TEXT("Attack"));
	IVFeedback::PlayAt(*this, TEXT("Swing"), 1500.f);
}

void AIVTeacherCharacter::PlayAbilityVisuals(uint8 Slot) const
{
	IVFeedback::PlayAction(*this, Slot == 0 ? TEXT("RollCall") : TEXT("NoRunning"));
}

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
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const float Bell = Match && Match->IsBellRinging() ? Config.BellSpeedMultiplier : 1.f;
	return (CarriedStudent ? Config.TeacherCarrySpeed : Config.TeacherSpeed) * Bell;
}

bool AIVTeacherCharacter::CanAct() const
{
	return Super::CanAct() && !bAttacking;	// 挥击途中不能抱人、放技能
}

bool AIVTeacherCharacter::IsGloating() const
{
	return IsHeldStill() && GetWorld()->GetTimeSeconds() - LastHitTime < 4.0;
}

bool AIVTeacherCharacter::CanAttack() const
{
	return CanAct() && !CarriedStudent;
}

void AIVTeacherCharacter::RequestAttack()
{
	if (CanAttack())
	{
		if (!HasAuthority())
		{
			PlayAttackVisuals();	// 本地立刻播动作，不等服务器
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
	// 远端老师自己已经在 RequestAttack 播过
	if (HasAuthority() || !IsLocallyControlled())
	{
		PlayAttackVisuals();
	}
}

void AIVTeacherCharacter::MulticastAttackLanded_Implementation(AIVStudentCharacter* Victim)
{
	OnAttackLanded(Victim);
	LastHitTime = GetWorld()->GetTimeSeconds();
	IVFeedback::FreezeAction(*this, 0.09f);
	IVFeedback::PlayAt(*this, TEXT("Hit"), 2500.f);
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
	// Q 版的头很大：夹在右臂外侧，不然会穿过老师的头。身体朝向和老师一样，横躺的样子由 Carried 动作决定
	const FVector Shoulder = GetActorRightVector() * 34.0 + FVector(0.0, 0.0, 6.0);
	const FTransform Socket = GetMesh()->GetSocketTransform(CarrySocket);
	Student.GetRootComponent()->SetRelativeLocationAndRotation(Socket.InverseTransformVector(Shoulder), Socket.InverseTransformRotation(GetActorQuat()));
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
	ApplySpeedModifier(0.f, Seconds, true);
}

void AIVTeacherCharacter::OnRep_CarriedStudent()
{
	RecalculateSpeed();
	if (CarriedStudent)
	{
		IVFeedback::PlayAction(*this, TEXT("Grab"));
	}
}
