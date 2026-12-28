#include "Characters/IVTeacherCharacter.h"

#include "Abilities/IVAbilities.h"
#include "Characters/IVStudentCharacter.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVTeacherCharacter::AIVTeacherCharacter()
{
	// 被砸晕时头上的星星，平时看不见
	const auto MakeEffect = [this](const FName Name)
	{
		UStaticMeshComponent* Effect = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Effect->SetupAttachment(RootComponent);
		Effect->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Effect->SetCastShadow(false);
		Effect->SetVisibility(false);
		return Effect;
	};
	StunRing = MakeEffect(TEXT("StunRing"));
	StunStars = { MakeEffect(TEXT("StunStar0")), MakeEffect(TEXT("StunStar1")), MakeEffect(TEXT("StunStar2")) };

	RedLight = CreateDefaultSubobject<USpotLightComponent>(TEXT("RedLight"));
	RedLight->SetupAttachment(RootComponent);
	RedLight->SetRelativeLocationAndRotation(FVector(20.0, 0.0, 70.0), FRotator(-24.0, 0.0, 0.0));
	RedLight->SetCastShadows(false);	// 会投影的话，手、尺和扛着的学生一晃就把光挡掉，看起来在闪
	RedLight->SetLightColor(FLinearColor(1.f, 0.02f, 0.01f));
	RedLight->bUseInverseSquaredFalloff = false;	// 平方衰减的灯，弯腰时头发凑近会亮成一团
	RedLight->SetLightFalloffExponent(1.5f);
	RedLight->SetIntensity(11.f);
	RedLight->SetAttenuationRadius(650.f);
	RedLight->SetInnerConeAngle(16.f);
	RedLight->SetOuterConeAngle(34.f);

	// 模型和握持角度在 BP_Teacher 里设置
	RecordBook = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RecordBook"));
	RecordBook->SetupAttachment(GetMesh(), TEXT("hand_l"));
	RecordBook->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ruler = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ruler"));
	Ruler->SetupAttachment(GetMesh(), TEXT("hand_r"));
	Ruler->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AIVTeacherCharacter::BeginPlay()
{
	Super::BeginPlay();
	StunRing->SetStaticMesh(IVFeedback::LoadMesh(TEXT("StunRing")));
	for (UStaticMeshComponent* Star : StunStars)
	{
		Star->SetStaticMesh(IVFeedback::LoadMesh(TEXT("StunStar")));
	}
}

void AIVTeacherCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TickStunStars(DeltaSeconds);
	TickCharge();
	RecordBook->SetVisibility(!IsInIntro());	// 开场要用这只手接尺
	TickRedLight(DeltaSeconds);
}

void AIVTeacherCharacter::TickRedLight(float DeltaSeconds)
{
	// 灯不投影，所以靠近墙时把光往脚边收，不让它漏到隔壁房间
	constexpr double Reach = 650.0;
	constexpr double Height = 160.0;	// 灯离地面
	const FVector Start = RedLight->GetComponentLocation();
	FHitResult Hit;
	const bool bWall = GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start + GetActorForwardVector() * Reach, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionQueryParams(SCENE_QUERY_STAT(IVRedLight), false, this));
	RedLightReach = FMath::FInterpTo(RedLightReach, bWall ? Hit.Distance : Reach, DeltaSeconds, 12.0);
	const double Aim = FMath::Clamp(RedLightReach * 0.8, 60.0, 360.0);
	RedLight->SetRelativeRotation(FRotator(-FMath::RadiansToDegrees(FMath::Atan2(Height, Aim)), 0.0, 0.0));
	const double Radius = FMath::Min(Reach, FMath::Sqrt(FMath::Square(RedLightReach) + FMath::Square(Height)) + 60.0);
	RedLight->SetAttenuationRadius(Radius);
	RedLight->SetIntensity(10.0 / FMath::Pow(1.0 - FMath::Square(Height / Radius), 1.5));	// 范围收短时，脚边一样亮
}

void AIVTeacherCharacter::TickStunStars(float DeltaSeconds)
{
	constexpr float PopSeconds = 0.18f;
	constexpr double Turn = 330.0;		// 度 / 秒，大约 1 秒一圈
	constexpr double Radius = 44.0;
	constexpr double AboveHead = 84.0;	// Q 版的头很高，从头部骨骼往上算
	StunShown = FMath::Clamp(StunShown + (IsDizzy() ? DeltaSeconds : -DeltaSeconds) / PopSeconds, 0.f, 1.f);
	const bool bShow = StunShown > 0.f;
	StunRing->SetVisibility(bShow);
	for (UStaticMeshComponent* Star : StunStars)
	{
		Star->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Center = GetMesh()->GetBoneLocation(TEXT("head")) + FVector(0.0, 0.0, AboveHead);
	const FRotator Tilt(8.0 * FMath::Sin(Now * 3.0), 0.0, 8.0 * FMath::Cos(Now * 3.0));	// 整圈轻轻摇晃
	const double Spin = FMath::Fmod(Now * Turn, 360.0);
	StunRing->SetWorldLocationAndRotation(Center, Tilt.Quaternion() * FRotator(0.0, Spin, 0.0).Quaternion());
	StunRing->SetWorldScale3D(FVector(StunShown));
	for (int32 Index = 0; Index < StunStars.Num(); ++Index)
	{
		const FVector Out = FRotator(0.0, Spin + 120.0 * Index, 0.0).Vector() * Radius * StunShown;
		const FVector Bob(0.0, 0.0, 4.0 * FMath::Sin(Now * 7.0 + Index * 2.1));
		StunStars[Index]->SetWorldLocationAndRotation(Center + Tilt.RotateVector(Out) + Bob, FRotator(0.0, Now * 200.0 + 40.0 * Index, 0.0));
		StunStars[Index]->SetWorldScale3D(FVector(StunShown));
	}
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

void AIVTeacherCharacter::PlayAbilityVisuals(uint8 Slot, AIVStudentCharacter* Target)
{
	Super::PlayAbilityVisuals(Slot, Target);
	IVFeedback::PlayAction(*this, Slot == 0 ? TEXT("RollCall") : TEXT("NoRunning"));
}

void AIVTeacherCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVTeacherCharacter, CarriedStudent);
	DOREPLIFETIME_CONDITION(AIVTeacherCharacter, bCharging, COND_SkipOwner);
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

float AIVTeacherCharacter::GetIntroSeconds() const
{
	return UIVMatchConfig::Get(this).TeacherIntroSeconds;
}

float AIVTeacherCharacter::GetIntroTurn(float Alpha) const
{
	// 黑幕后从正面绕一圈，停在右前方看老师挥尺，再绕到背后。时间和 Tools/Art/moves.py 的 Teacher_Intro 对准
	return 180.f + 410.f * FMath::SmoothStep(0.10f, 0.71f, Alpha) + 130.f * FMath::SmoothStep(0.89f, 1.f, Alpha);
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

// ---------------------------------------------------------------- 蓄力

namespace
{
	constexpr double AttackTapSeconds = 0.2;	// 比这更短就是点一下
}

void AIVTeacherCharacter::OnAttackPressed()
{
	if (HoldTime < 0.0 && CanAttack() && GetAimSlot() == INDEX_NONE)
	{
		HoldTime = GetWorld()->GetTimeSeconds();
	}
}

void AIVTeacherCharacter::OnAttackReleased()
{
	if (HoldTime >= 0.0)
	{
		const bool bCharged = GetCharge() >= 1.f;
		HoldTime = -1.0;
		RequestAttack(bCharged);
		SetCharging(false);
	}
}

void AIVTeacherCharacter::CancelAim()
{
	Super::CancelAim();
	HoldTime = -1.0;
	SetCharging(false);
}

float AIVTeacherCharacter::GetCharge() const
{
	const double Held = HoldTime >= 0.0 ? GetWorld()->GetTimeSeconds() - HoldTime : 0.0;
	return Held > AttackTapSeconds ? FMath::Min(static_cast<float>(Held) / UIVMatchConfig::Get(this).ChargeSeconds, 1.f) : 0.f;
}

void AIVTeacherCharacter::TickCharge()
{
	if (HoldTime < 0.0)
	{
		return;
	}
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (!CanAttack())
	{
		HoldTime = -1.0;
		SetCharging(false);
	}
	else if (GetWorld()->GetTimeSeconds() - HoldTime > Config.ChargeSeconds + Config.ChargeHoldSeconds)
	{
		OnAttackReleased();	// 不能一直举着等
	}
	else
	{
		SetCharging(GetCharge() > 0.f);
	}
}

void AIVTeacherCharacter::SetCharging(bool bInCharging)
{
	if (bCharging == bInCharging)
	{
		return;
	}
	bCharging = bInCharging;
	ChargeStartTime = GetWorld()->GetTimeSeconds();
	if (!HasAuthority())
	{
		ServerSetCharging(bInCharging);
	}
}

void AIVTeacherCharacter::ServerSetCharging_Implementation(bool bInCharging)
{
	SetCharging(bInCharging && CanAttack());
}

void AIVTeacherCharacter::RequestAttack(bool bCharged)
{
	if (CanAttack())
	{
		if (!HasAuthority())
		{
			PlayAttackVisuals();	// 本地立刻播动作，不等服务器
		}
		ServerAttack(bCharged);
	}
}

void AIVTeacherCharacter::ServerAttack_Implementation(bool bCharged)
{
	if (!CanAttack())
	{
		return;
	}
	// 服务器自己量蓄了多久；开始得晚了一点是网络延迟
	constexpr double NetworkGrace = 0.3;
	bChargedSwing = bCharged && bCharging && GetWorld()->GetTimeSeconds() - ChargeStartTime >= UIVMatchConfig::Get(this).ChargeSeconds - AttackTapSeconds - NetworkGrace;
	bCharging = false;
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
	AIVStudentCharacter* Victim = FindAttackVictim(bChargedSwing ? Config.ChargedAttackRange : Config.AttackRange);
	const bool bHit = Victim && Victim->GetStatus()->ApplyHit();
	if (bHit)
	{
		if (AIVPlayerState* State = GetPlayerState<AIVPlayerState>())
		{
			++State->EditStats().Hits;
		}
		MulticastAttackLanded(Victim);
	}
	if (bHit)
	{
		ApplySpeedModifier(0.f, Config.AttackHitRecovery);
	}
	else
	{
		ApplySpeedModifier(Config.AttackMissSpeed, bChargedSwing ? Config.ChargedMissRecovery : Config.AttackMissRecovery, EIVSpeedReason::Recover);
	}
}

AIVStudentCharacter* AIVTeacherCharacter::FindAttackVictim(float Range) const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	const FVector Start = GetActorLocation();
	const FVector End = Start + GetActorForwardVector() * (Range - Config.AttackRadius);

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
		SightParams.AddIgnoredActor(Student->GetManeuverObstacle());	// 正在翻的柜台、正在推的架子挡不住尺
		if (!GetWorld()->LineTraceTestByChannel(Start, Student->GetActorLocation(), ECC_Visibility, SightParams))
		{
			return Student;
		}
	}
	return nullptr;
}

namespace
{
	/** 被抱着的学生改看老师的镜头，放手后换回自己的。由服务器切换，客户端才会收到老师的镜头方向。 */
	void SetStudentView(const AIVStudentCharacter& Student, AActor& Target, const FRotator* Facing = nullptr)
	{
		APlayerController* Player = Student.GetController<APlayerController>();
		if (!Player)
		{
			return;
		}
		if (Facing)
		{
			Player->ClientSetRotation(FRotator(-10.0, Facing->Yaw, 0.0));	// 画面方向接着老师的，不会突然转头
		}
		Player->SetViewTarget(&Target);
	}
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
	SetStudentView(Student, *this);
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
		const FRotator Facing = GetViewRotation();
		SetStudentView(*Student, *Student, &Facing);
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
		if (NewState == EIVStudentState::Warned)
		{
			Interaction->StopInteraction();
			ApplySpeedModifier(0.f, UIVMatchConfig::Get(this).StruggleStaggerSeconds, EIVSpeedReason::Stagger);
		}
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
	bCharging = false;
	Interaction->StopInteraction();
	ApplySpeedModifier(0.f, Seconds, EIVSpeedReason::Dizzy);
}

void AIVTeacherCharacter::OnRep_CarriedStudent()
{
	RecalculateSpeed();
	if (CarriedStudent)
	{
		IVFeedback::PlayAction(*this, TEXT("Grab"));
	}
}
