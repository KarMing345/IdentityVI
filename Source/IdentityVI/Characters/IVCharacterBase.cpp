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
	TickVaultVisual(DeltaSeconds);
	if (GetWorld()->GetTimeSeconds() < EarlyPressUntil && Interaction->TryStartTap())
	{
		EarlyPressUntil = 0.0;
	}
}

void AIVCharacterBase::VaultTo(const FVector& Destination)
{
	check(HasAuthority());
	const FVector From = GetActorLocation();
	if (TeleportTo(Destination, GetActorRotation()))
	{
		MulticastVaulted(From, GetActorLocation());
	}
}

void AIVCharacterBase::MulticastVaulted_Implementation(FVector From, FVector To)
{
	IVFeedback::PlayAction(*this, TEXT("Vault"), true);
	if (IsLocallyControlled() && !HasAuthority())
	{
		SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);
	}
	// 其他玩家的角色由移动组件自己平滑，这里不能再改模型位置
	if (GetLocalRole() != ROLE_SimulatedProxy)
	{
		VaultOffset = From - To;
		VaultTime = 0.f;
	}
}

void AIVCharacterBase::TickVaultVisual(float DeltaSeconds)
{
	if (VaultTime < 0.f)
	{
		return;
	}
	constexpr float VaultVisualSeconds = 0.3f;
	constexpr double JumpHeight = 50.0;
	VaultTime += DeltaSeconds;
	const float Alpha = FMath::Clamp(VaultTime / VaultVisualSeconds, 0.f, 1.f);
	const FVector Offset = VaultOffset * (1.0 - Alpha) + FVector(0.0, 0.0, FMath::Sin(Alpha * UE_PI) * JumpHeight);
	GetMesh()->SetRelativeLocation(GetBaseTranslationOffset() + GetActorTransform().InverseTransformVectorNoScale(Offset));
	if (Alpha >= 1.f)
	{
		GetMesh()->SetRelativeLocation(GetBaseTranslationOffset());
		VaultTime = -1.f;
	}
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
	if (Interaction->FindBestTarget())
	{
		Interaction->RequestStart();
	}
	else
	{
		EarlyPressUntil = GetWorld()->GetTimeSeconds() + EarlySeconds;
	}
}
void AIVCharacterBase::InteractReleased() { Interaction->RequestStop(); }
void AIVCharacterBase::AttackPressed() { OnAttackPressed(); }
void AIVCharacterBase::AbilityPressed(uint8 Slot) { Abilities->ServerActivate(Slot); }

bool AIVCharacterBase::CanAct() const
{
	return !(IsSpeedModifierActive() && SpeedModifier.Multiplier <= 0.f);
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
