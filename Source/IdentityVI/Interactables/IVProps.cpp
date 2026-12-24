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

// ---------------------------------------------------------------- 书车

AIVBookCart::AIVBookCart()
{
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
	return CartState != EIVCartState::Broken;
}

float AIVBookCart::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (Character.IsA<AIVTeacherCharacter>())
	{
		return Config.CartBreakSeconds;
	}
	return CartState == EIVCartState::Standing ? Config.CartDropSeconds : Config.StudentVaultSeconds;
}

float AIVBookCart::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Character);
	return Student && CartState == EIVCartState::Dropped ? Student->GetRoleData().VaultRate : 1.f;
}

void AIVBookCart::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Participants[0]))
	{
		if (CartState == EIVCartState::Dropped)
		{
			// 翻到另一侧
			FVector Local = GetActorTransform().InverseTransformPosition(Student->GetActorLocation());
			Local.X = Local.X > 0.0 ? -100.0 : 100.0;
			Local.Y = FMath::Clamp(Local.Y, -80.0, 80.0);
			Student->VaultTo(GetActorTransform().TransformPosition(Local));
			Student->GetNoise()->AddNoise(Config.NoiseVault);
			return;
		}
		CartState = EIVCartState::Dropped;
		Student->GetNoise()->AddNoise(Config.NoiseCart);

		TArray<AActor*> Inside;
		StunZone->GetOverlappingActors(Inside, AIVTeacherCharacter::StaticClass());
		for (AActor* Actor : Inside)
		{
			CastChecked<AIVTeacherCharacter>(Actor)->Stun(Config.CartStunSeconds);
		}
	}
	else
	{
		CartState = EIVCartState::Broken;
	}
	OnRep_CartState();
}

void AIVBookCart::OnRep_CartState()
{
	if (CartState == EIVCartState::Dropped)
	{
		Mesh->SetRelativeTransform(DroppedMeshTransform);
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
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	return Character.IsA<AIVTeacherCharacter>() ? Config.TeacherVaultSeconds : Config.StudentVaultSeconds;
}

float AIVVaultPoint::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Character);
	return Student ? Student->GetRoleData().VaultRate : 1.f;
}

void AIVVaultPoint::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	AIVCharacterBase* Character = Participants[0];
	const FVector Location = Character->GetActorLocation();
	const FVector A = SideA->GetComponentLocation();
	const FVector B = SideB->GetComponentLocation();
	const FVector Destination = FVector::DistSquared(Location, A) < FVector::DistSquared(Location, B) ? B : A;
	Character->VaultTo(Destination);

	if (AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Character))
	{
		Student->NoteVault(this);
		Student->GetNoise()->AddNoise(UIVMatchConfig::Get(this).NoiseVault);
	}
}

// ---------------------------------------------------------------- 通风口

void AIVVent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVVent, bOpen);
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
	SetMaterialByName(*Mesh, bOpen ? TEXT("VentOpen") : TEXT("Vent"));
}

void AIVVent::OnRep_Open()
{
	RefreshVisual();
	IVFeedback::PlayAt(*this, TEXT("Vent"), 4000.f);
	OnVisualStateChanged();
}
