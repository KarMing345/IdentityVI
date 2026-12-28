#include "Interactables/IVExitDoor.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameMode.h"
#include "Core/IVGameState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AIVExitDoor::AIVExitDoor()
{
	Interactable->bKeepParticipantsOnComplete = true;
	EscapeZone = CreateDefaultSubobject<UBoxComponent>(TEXT("EscapeZone"));
	EscapeZone->SetupAttachment(SceneRoot);
	EscapeZone->SetRelativeLocation(FVector(250.0, 0.0, 100.0));
	EscapeZone->SetBoxExtent(FVector(100.0, 200.0, 100.0));
	EscapeZone->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));

	// 位置和大小跟 Tools/Art/props.py 的 keypad() 一样
	static const ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	KeypadOutline = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KeypadOutline"));
	KeypadOutline->SetupAttachment(SceneRoot);
	KeypadOutline->SetStaticMesh(Cube.Object);
	KeypadOutline->SetRelativeLocation(FVector(-16.0, 176.0, 125.0));
	KeypadOutline->SetRelativeScale3D(FVector(0.08, 0.32, 0.5));
	KeypadOutline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	KeypadOutline->SetCastShadow(false);
	KeypadOutline->SetRenderInMainPass(false);
	KeypadOutline->SetRenderInDepthPass(false);	// 不然会挡住真的密码机，变成一块黑色
}

void AIVExitDoor::SetKeypadOutline(int32 Color)
{
	KeypadOutline->SetCustomDepthStencilValue(Color);
	KeypadOutline->SetRenderCustomDepth(Color > 0);
}

void AIVExitDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVExitDoor, bOpen);
	DOREPLIFETIME(AIVExitDoor, bLocked);
	DOREPLIFETIME(AIVExitDoor, CorrectDigits);
}

void AIVExitDoor::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		EscapeZone->OnComponentBeginOverlap.AddDynamic(this, &AIVExitDoor::HandleEscapeOverlap);
	}
}

bool AIVExitDoor::CanInteract(const AIVCharacterBase& Character) const
{
	const AIVGameState* State = GetWorld()->GetGameState<AIVGameState>();
	return !bOpen && !bLocked && State && State->GetPhase() == EIVMatchPhase::ExitPowered && Character.IsA<AIVStudentCharacter>();
}

float AIVExitDoor::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return UIVMatchConfig::Get(this).SecondsPerDigit;
}

float AIVExitDoor::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	return PendingDigit == INDEX_NONE ? 0.f : 1.f;
}

void AIVExitDoor::SubmitDigit(int32 Digit)
{
	if (PendingDigit == INDEX_NONE)
	{
		PendingDigit = Digit;
	}
}

void AIVExitDoor::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	const AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>();
	const int32 Digit = PendingDigit;
	PendingDigit = INDEX_NONE;
	if (!GameMode)
	{
		return;
	}

	if (GameMode->IsPasswordDigitCorrect(CorrectDigits, Digit))
	{
		++CorrectDigits;
		if (CorrectDigits >= GameMode->GetPasswordLength())
		{
			Open();
			return;
		}
	}
	else
	{
		const float LockSeconds = UIVMatchConfig::Get(this).WrongDigitLockSeconds;
		bLocked = true;
		Interactable->RemoveAllParticipants();
		GetWorldTimerManager().SetTimer(LockTimer, this, &AIVExitDoor::Unlock, LockSeconds, false);
		GameMode->RevealToTeacher(GetActorLocation(), LockSeconds, EIVRevealReason::WrongPassword);
	}
	OnRep_State();
}

void AIVExitDoor::Unlock()
{
	bLocked = false;
	OnRep_State();
}

void AIVExitDoor::Open()
{
	bOpen = true;
	Interactable->RemoveAllParticipants();
	OnRep_State();

	TArray<AActor*> Inside;
	EscapeZone->GetOverlappingActors(Inside, AIVStudentCharacter::StaticClass());
	for (AActor* Actor : Inside)
	{
		TryEscape(Actor);
	}
}

void AIVExitDoor::OnRep_State()
{
	RefreshVisual();
	if (bOpen && !bWasOpen)
	{
		IVFeedback::PlayAt(*this, TEXT("Door"), 5000.f);
	}
	if (bLocked && !bWasLocked)
	{
		IVFeedback::PlayAt(*this, TEXT("Alarm"), 5000.f);
	}
	bWasOpen = bOpen;
	bWasLocked = bLocked;
	OnVisualStateChanged();
}

void AIVExitDoor::RefreshVisual()
{
	if (bOpen)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetAltVisual(true);
	}
}

void AIVExitDoor::HandleEscapeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	TryEscape(OtherActor);
}

void AIVExitDoor::TryEscape(AActor* Actor) const
{
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Actor);
	if (bOpen && Student)
	{
		// 倒地或被押送的学生会被状态机拒绝
		Student->GetStatus()->TrySetState(EIVStudentState::Escaped);
	}
}
