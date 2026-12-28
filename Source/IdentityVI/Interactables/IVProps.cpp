#include "Interactables/IVProps.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameMode.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

// ---------------------------------------------------------------- 书车

AIVBookCart::AIVBookCart()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;	// 只有倒下的那一刻需要
	StunZone = CreateDefaultSubobject<UBoxComponent>(TEXT("StunZone"));
	StunZone->SetupAttachment(SceneRoot);
	StunZone->SetBoxExtent(FVector(120.0, 80.0, 100.0));
	StunZone->SetRelativeLocation(FVector(0.0, 0.0, 100.0));
	StunZone->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
}

void AIVBookCart::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVBookCart, CartState);
}

bool AIVBookCart::CanInteract(const AIVCharacterBase& Character) const
{
	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		return CartState == EIVCartState::Dropped && !Teacher->GetCarriedStudent();
	}
	return CartState == EIVCartState::Standing || CartState == EIVCartState::Dropped;
}

float AIVBookCart::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	// 学生推倒或翻过去都是按下就做动作，没有进度条
	return Character.IsA<AIVTeacherCharacter>() ? UIVMatchConfig::Get(this).CartBreakSeconds : 0.f;
}

EIVInteractKey AIVBookCart::GetKey(const AIVCharacterBase& Character) const
{
	return Character.IsA<AIVStudentCharacter>() ? EIVInteractKey::Jump : EIVInteractKey::Use;
}

void AIVBookCart::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Participants[0]))
	{
		const FTransform& Place = GetActorTransform();
		const FVector Local = Place.InverseTransformPosition(Student->GetActorLocation());
		const double Side = Local.X > 0.0 ? 1.0 : -1.0;
		const double Y = FMath::Clamp(Local.Y, -60.0, 60.0);
		if (CartState == EIVCartState::Dropped)
		{
			constexpr float BodyHeight = 48.f;
			Student->ClimbOver(*this, Place.TransformPosition(FVector(Side * 62.0, Y, Local.Z)), Place.TransformPosition(FVector(Side * -100.0, Y, Local.Z)),
				BodyHeight, Config.StudentVaultSeconds / Student->GetRoleData().VaultRate);
			Student->GetNoise()->AddNoise(Config.NoiseVault);
			return;
		}
		// 退到架子倒下的范围外面，才不会被自己推倒的架子压住
		const FVector Stand(Side * FMath::Max(FMath::Abs(Local.X), 85.0), Local.Y, Local.Z);
		Student->PushOver(*this, Place.TransformPosition(Stand), Place.TransformPosition(FVector(0.0, 75.0, 0.0)), Config.CartDropSeconds);
		Student->GetNoise()->AddNoise(Config.NoiseCart);
		CartState = EIVCartState::Falling;
		GetWorldTimerManager().SetTimer(LandTimer, this, &AIVBookCart::Land, Config.CartDropSeconds, false);
	}
	else
	{
		CartState = EIVCartState::Broken;
	}
	OnRep_CartState();
}

void AIVBookCart::Land()
{
	CartState = EIVCartState::Dropped;
	TArray<AActor*> Inside;
	StunZone->GetOverlappingActors(Inside, AIVTeacherCharacter::StaticClass());
	for (AActor* Actor : Inside)
	{
		CastChecked<AIVTeacherCharacter>(Actor)->Stun(UIVMatchConfig::Get(this).CartStunSeconds);
	}
	OnRep_CartState();
}

void AIVBookCart::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FallTime += DeltaSeconds;
	if (CartState == EIVCartState::Falling)
	{
		// 学生先顶一下，架子才开始倒，越倒越快。Center 和 Half 是 props.py 里站着的架子的中心与半尺寸
		constexpr double ShoveSeconds = 0.14;
		const FVector Center(0.0, 75.0, 88.0);
		const FVector2D Half(28.0, 88.0);
		const double Seconds = FMath::Max(UIVMatchConfig::Get(this).CartDropSeconds - ShoveSeconds, 0.1);
		const double Alpha = FMath::Pow(FMath::Clamp((FallTime - ShoveSeconds) / Seconds, 0.0, 1.0), 2.2);
		const double Angle = Alpha * UE_DOUBLE_HALF_PI;
		const FQuat Turn(FVector::XAxisVector, Angle);
		// 绕着底边转；轮子同时往墙边滑一点，最后刚好和倒下的模型重合
		const FVector At(0.0, Center.Y - Half.X + Half.X * FMath::Cos(Angle) - Half.Y * FMath::Sin(Angle) + 59.0 * Alpha, Half.Y * FMath::Cos(Angle) + Half.X * FMath::Sin(Angle) + 5.0 * Alpha);
		Visual->SetRelativeLocationAndRotation(At - Turn.RotateVector(Center), Turn);
		return;
	}
	// 落地后弹一下
	constexpr float BounceSeconds = 0.28f;
	const float Alpha = FMath::Clamp(FallTime / BounceSeconds, 0.f, 1.f);
	Visual->SetRelativeLocation(FVector(0.0, 0.0, 9.0 * FMath::Abs(FMath::Sin(Alpha * UE_TWO_PI)) * FMath::Square(1.f - Alpha)));
	if (Alpha >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}

void AIVBookCart::OnRep_CartState()
{
	if (CartState == EIVCartState::Falling)
	{
		FallTime = 0.f;
		SetActorTickEnabled(true);
	}
	else if (CartState == EIVCartState::Dropped)
	{
		FallTime = 0.f;
		SetActorTickEnabled(true);
		Visual->SetRelativeTransform(FTransform::Identity);
		Mesh->SetRelativeTransform(DroppedMeshTransform);
		SetAltVisual(true);
		IVFeedback::PlayAt(*this, TEXT("Cart"), 3000.f);
	}
	else if (CartState == EIVCartState::Broken)
	{
		SetActorHiddenInGame(true);
		SetActorEnableCollision(false);
	}
	OnVisualStateChanged();
}

// ---------------------------------------------------------------- 翻越点

AIVVaultPoint::AIVVaultPoint()
{
	SideA = CreateDefaultSubobject<USceneComponent>(TEXT("SideA"));
	SideA->SetupAttachment(SceneRoot);
	SideA->SetRelativeLocation(FVector(100.0, 0.0, 100.0));
	SideB = CreateDefaultSubobject<USceneComponent>(TEXT("SideB"));
	SideB->SetupAttachment(SceneRoot);
	SideB->SetRelativeLocation(FVector(-100.0, 0.0, 100.0));
}

bool AIVVaultPoint::CanInteract(const AIVCharacterBase& Character) const
{
	if (const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Character))
	{
		return !Student->IsVaultBlocked(this);
	}
	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character);
	return !Teacher || !Teacher->GetCarriedStudent();
}

float AIVVaultPoint::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return 0.f;	// 按下就开始爬
}

EIVInteractKey AIVVaultPoint::GetKey(const AIVCharacterBase& Character) const
{
	return Character.IsA<AIVStudentCharacter>() ? EIVInteractKey::Jump : EIVInteractKey::Use;
}

void AIVVaultPoint::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	AIVCharacterBase* Character = Participants[0];
	const FTransform& Place = GetActorTransform();
	const FVector Local = Place.InverseTransformPosition(Character->GetActorLocation());
	const bool bFromA = FVector::DistSquared(Character->GetActorLocation(), SideA->GetComponentLocation()) < FVector::DistSquared(Character->GetActorLocation(), SideB->GetComponentLocation());
	const double Side = bFromA ? 1.0 : -1.0;
	const double Y = FMath::Clamp(Local.Y, -70.0, 70.0);	// 开口两边是墙
	const FVector Far = (bFromA ? SideB : SideA)->GetRelativeLocation();
	constexpr float BodyHeight = 88.f;	// 柜台高 110，蹲着踩过去
	AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Character);
	const float Seconds = Student ? Config.StudentVaultSeconds / Student->GetRoleData().VaultRate : Config.TeacherVaultSeconds;
	Character->ClimbOver(*this, Place.TransformPosition(FVector(Side * 62.0, Y, Local.Z)), Place.TransformPosition(FVector(Far.X, Y, Local.Z)), BodyHeight, Seconds);

	if (Student)
	{
		Student->NoteVault(this);
		Student->GetNoise()->AddNoise(Config.NoiseVault);
	}
}

// ---------------------------------------------------------------- 通风口

void AIVVent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVVent, bOpen);
	DOREPLIFETIME(AIVVent, bAppeared);
}

void AIVVent::Appear()
{
	bAppeared = true;
	RefreshVisual();
}

void AIVVent::SetOpen(bool bInOpen)
{
	bOpen = bInOpen;
	OnRep_Open();
}

bool AIVVent::CanInteract(const AIVCharacterBase& Character) const
{
	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character);
	return bOpen && (!Teacher || !Teacher->GetCarriedStudent());
}

float AIVVent::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	return Character.IsA<AIVTeacherCharacter>() ? Config.VentCloseSeconds : Config.VentEscapeSeconds;
}

void AIVVent::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	if (const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Participants[0]))
	{
		Student->GetStatus()->TrySetState(EIVStudentState::Escaped);
	}
	else if (AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
	{
		SetOpen(false);
		GameMode->HandleVentClosed();
	}
}

void AIVVent::RefreshVisual()
{
	SetActorHiddenInGame(!bAppeared);
	SetActorEnableCollision(bAppeared);
	SetAltVisual(bOpen);
}

void AIVVent::OnRep_Open()
{
	RefreshVisual();
	IVFeedback::PlayAt(*this, TEXT("Vent"), 4000.f);
	OnVisualStateChanged();
}
