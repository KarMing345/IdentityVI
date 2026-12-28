#include "Characters/IVCharacterBase.h"

#include "Camera/CameraComponent.h"
#include "Characters/IVMovementComponent.h"
#include "Components/IVAbilityComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVSettings.h"
#include "Data/IVMatchConfig.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

AIVCharacterBase::AIVCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UIVMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.0, 540.0, 0.0);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 350.f;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->SocketOffset = FVector(0.0, 0.0, 92.0);	// Q 版的头很大，镜头抬高才不会挡住正前方
	CameraBoom->bEnableCameraLag = true;	// 翻越时镜头平滑跟上
	CameraBoom->CameraLagSpeed = 14.f;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	Interaction = CreateDefaultSubobject<UIVInteractionComponent>(TEXT("Interaction"));
	Abilities = CreateDefaultSubobject<UIVAbilityComponent>(TEXT("Abilities"));
}

void AIVCharacterBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVCharacterBase, SpeedModifier);
}

void AIVCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	RecalculateSpeed();
}

void AIVCharacterBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RecalculateSpeed();	// 只写两个数字；每帧算可以省去为每种状态改变单独通知
	TickManeuver(DeltaSeconds);
	if (GetWorld()->GetTimeSeconds() < EarlyPressUntil && Interaction->TryStartTap())
	{
		EarlyPressUntil = 0.0;
	}
}

// ---------------------------------------------------------------- 翻越和推架子

FVector FIVManeuver::GetLocation(float Alpha) const
{
	if (!bClimb)
	{
		return FMath::Lerp(From, To, static_cast<double>(FMath::SmoothStep(0.f, 0.3f, Alpha)));
	}
	const FVector Near = FMath::Lerp(From, Edge, static_cast<double>(FMath::SmoothStep(0.f, 0.2f, Alpha)));
	FVector Location = FMath::Lerp(Near, To, static_cast<double>(FMath::SmoothStep(0.2f, 0.85f, Alpha)));
	Location.Z += Height * (FMath::SmoothStep(0.08f, 0.38f, Alpha) - FMath::SmoothStep(0.62f, 0.92f, Alpha));
	return Location;
}

void AIVCharacterBase::ClimbOver(AActor& Obstacle, const FVector& Edge, const FVector& Far, float Height, float Seconds)
{
	check(HasAuthority());
	FIVManeuver Route;
	Route.Obstacle = &Obstacle;
	Route.From = GetActorLocation();
	// 两侧地面一样高
	Route.Edge = FVector(Edge.X, Edge.Y, Route.From.Z);
	Route.To = FVector(Far.X, Far.Y, Route.From.Z);
	Route.Yaw = static_cast<float>((Route.To - Route.Edge).Rotation().Yaw);
	Route.Height = Height;
	Route.Seconds = Seconds;
	Route.bClimb = true;
	MulticastManeuver(Route);
}

void AIVCharacterBase::PushOver(AActor& Obstacle, const FVector& Place, const FVector& Toward, float Seconds)
{
	check(HasAuthority());
	FIVManeuver Route;
	Route.Obstacle = &Obstacle;
	Route.From = GetActorLocation();
	Route.To = FVector(Place.X, Place.Y, Route.From.Z);
	Route.Yaw = static_cast<float>((Toward - Route.To).Rotation().Yaw);
	Route.Seconds = Seconds;
	MulticastManeuver(Route);
}

void AIVCharacterBase::MulticastManeuver_Implementation(const FIVManeuver& InManeuver)
{
	if (GetAttachParentActor())
	{
		return;	// 通知到达前已经被抱走了
	}
	Maneuver = InManeuver;
	ManeuverTime = 0.f;
	IVFeedback::PlayAction(*this, Maneuver.bClimb ? TEXT("ClimbOver") : TEXT("PushOver"), true, Maneuver.Seconds);
	// 别人的角色跟着服务器复制来的位置走；这里只有服务器和本人需要自己移动
	if (GetLocalRole() != ROLE_SimulatedProxy)
	{
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
		if (HasAuthority())
		{
			GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = true;	// 客户端会慢半拍，不要一直拉回来
		}
	}
}

void AIVCharacterBase::TickManeuver(float DeltaSeconds)
{
	if (!IsManeuvering())
	{
		return;
	}
	ManeuverTime += DeltaSeconds;
	const float Alpha = FMath::Clamp(ManeuverTime / FMath::Max(Maneuver.Seconds, 0.05f), 0.f, 1.f);
	if (GetLocalRole() != ROLE_SimulatedProxy)
	{
		if (GetCharacterMovement()->MovementMode != MOVE_None)
		{
			GetCharacterMovement()->DisableMovement();	// 服务器先做完时，它的修正会让本地提早能走动
		}
		const FRotator Facing = FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.0, Maneuver.Yaw, 0.0), DeltaSeconds, 900.f);
		SetActorLocationAndRotation(Maneuver.GetLocation(Alpha), Facing, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (Alpha < 1.f)
	{
		return;
	}
	CancelManeuver();
	if (GetLocalRole() != ROLE_SimulatedProxy)
	{
		if (HasAuthority())
		{
			TeleportTo(Maneuver.To, GetActorRotation());	// 落点刚好有人时，会让到旁边
		}
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
}

void AIVCharacterBase::CancelManeuver()
{
	ManeuverTime = -1.f;
	GetCharacterMovement()->bIgnoreClientMovementErrorChecksAndCorrection = false;
}

void AIVCharacterBase::PawnClientRestart()
{
	Super::PawnClientRestart();
	const APlayerController* Player = GetController<APlayerController>();
	const ULocalPlayer* LocalPlayer = Player ? Player->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (Input)
	{
		Input->ClearAllMappings();
		for (const UInputMappingContext* Mapping : InputMappings)
		{
			if (Mapping)
			{
				Input->AddMappingContext(Mapping, 0);
			}
		}
	}
}

void AIVCharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	// 输入资源在蓝图子类里指定；没指定的动作直接跳过
	if (MoveAction)
	{
		Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AIVCharacterBase::Move);
	}
	if (LookAction)
	{
		Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AIVCharacterBase::Look);
	}
	if (MouseLookAction)
	{
		Input->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AIVCharacterBase::Look);
	}
	if (CrouchAction)
	{
		Input->BindAction(CrouchAction, ETriggerEvent::Started, this, &AIVCharacterBase::CrouchPressed);
		Input->BindAction(CrouchAction, ETriggerEvent::Completed, this, &AIVCharacterBase::CrouchReleased);
	}
	if (InteractAction)
	{
		Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AIVCharacterBase::InteractPressed);
		Input->BindAction(InteractAction, ETriggerEvent::Completed, this, &AIVCharacterBase::InteractReleased);
	}
	if (AttackAction)
	{
		Input->BindAction(AttackAction, ETriggerEvent::Started, this, &AIVCharacterBase::AttackPressed);
	}
	if (Ability1Action)
	{
		Input->BindAction(Ability1Action, ETriggerEvent::Started, this, &AIVCharacterBase::AbilityPressed, static_cast<uint8>(0));
	}
	if (Ability2Action)
	{
		Input->BindAction(Ability2Action, ETriggerEvent::Started, this, &AIVCharacterBase::AbilityPressed, static_cast<uint8>(1));
	}
}

void AIVCharacterBase::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotationMatrix Yaw(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	AddMovementInput(Yaw.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(Yaw.GetUnitAxis(EAxis::Y), Axis.X);
}

void AIVCharacterBase::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>() * UIVSettings::Get().MouseSpeed;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void AIVCharacterBase::CrouchPressed() { Crouch(); }
void AIVCharacterBase::CrouchReleased() { UnCrouch(); }
void AIVCharacterBase::InteractPressed()
{
	constexpr double EarlySeconds = 0.35;
	if (Interaction->FindBestTarget(EIVInteractKey::Use))
	{
		Interaction->RequestStart(EIVInteractKey::Use);
	}
	else
	{
		EarlyPressUntil = GetWorld()->GetTimeSeconds() + EarlySeconds;
	}
}
void AIVCharacterBase::InteractReleased() { Interaction->RequestStop(EIVInteractKey::Use); }
void AIVCharacterBase::AttackPressed() { OnAttackPressed(); }
void AIVCharacterBase::AbilityPressed(uint8 Slot) { Abilities->ServerActivate(Slot); }

bool AIVCharacterBase::CanAct() const
{
	return !IsManeuvering() && !(IsSpeedModifierActive() && SpeedModifier.Multiplier <= 0.f);
}

void AIVCharacterBase::ApplySpeedModifier(float Multiplier, float Seconds, bool bDizzy)
{
	check(HasAuthority());
	SpeedModifier.Multiplier = Multiplier;
	SpeedModifier.bDizzy = bDizzy;
	SpeedModifier.EndServerTime = GetServerTime() + Seconds;
	OnRep_SpeedModifier();
}

void AIVCharacterBase::OnRep_SpeedModifier()
{
	RecalculateSpeed();
	const float Remaining = static_cast<float>(SpeedModifier.EndServerTime - GetServerTime());
	if (Remaining > 0.f)
	{
		// 多等一小段，确保触发时倍率已经过期
		GetWorldTimerManager().SetTimer(SpeedModifierTimer, this, &AIVCharacterBase::RecalculateSpeed, Remaining + 0.02f, false);
	}
}

bool AIVCharacterBase::IsSpeedModifierActive() const
{
	return GetServerTime() < SpeedModifier.EndServerTime;
}

double AIVCharacterBase::GetServerTime() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : 0.0;
}

void AIVCharacterBase::RecalculateSpeed()
{
	const float Multiplier = IsSpeedModifierActive() ? SpeedModifier.Multiplier : 1.f;
	const float Speed = GetBaseSpeed() * Multiplier;
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	// 取较小值：蹲着倒地或被定身时，不能反而用蹲走速度移动
	GetCharacterMovement()->MaxWalkSpeedCrouched = FMath::Min(Speed, UIVMatchConfig::Get(this).StudentCrouchSpeed * Multiplier);
}
