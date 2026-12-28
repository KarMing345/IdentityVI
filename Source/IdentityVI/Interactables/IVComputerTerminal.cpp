#include "Interactables/IVComputerTerminal.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameMode.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"

AIVComputerTerminal::AIVComputerTerminal()
{
	Interactable->MaxParticipants = 3;
	Interactable->bKeepProgress = true;

	Screen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Screen"));
	Screen->SetupAttachment(SceneRoot);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);
	ScreenLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("ScreenLight"));
	ScreenLight->SetupAttachment(SceneRoot);
	ScreenLight->SetRelativeLocation(FVector(45.0, 0.0, 110.0));
	ScreenLight->SetAttenuationRadius(420.f);
	ScreenLight->SetIntensityUnits(ELightUnits::Candelas);
	ScreenLight->SetIntensity(3.f);
	ScreenLight->SetCastShadows(false);

	Fan = CreateDefaultSubobject<UAudioComponent>(TEXT("Fan"));
	Fan->SetupAttachment(SceneRoot);
	Fan->bAutoActivate = false;
	Fan->bOverrideAttenuation = true;
	Fan->AttenuationOverrides.AttenuationShapeExtents = FVector(100.0, 0.0, 0.0);
	Fan->AttenuationOverrides.FalloffDistance = 1100.f;	// GDD：12 m 内听得到
}

void AIVComputerTerminal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AIVComputerTerminal, bEnabled);
	DOREPLIFETIME(AIVComputerTerminal, bSwitchedOff);
	DOREPLIFETIME(AIVComputerTerminal, bCompleted);
}

void AIVComputerTerminal::SetEnabledForMatch(bool bInEnabled)
{
	bEnabled = bInEnabled;
	OnRep_State();
}

void AIVComputerTerminal::SwitchOff()
{
	if (bEnabled && !bCompleted && !bSwitchedOff)
	{
		bSwitchedOff = true;
		Interactable->RemoveAllParticipants();
		OnRep_State();
	}
}

void AIVComputerTerminal::OnRep_State()
{
	RefreshVisual();
	OnVisualStateChanged();
}

void AIVComputerTerminal::RefreshVisual()
{
	// 开场也要执行一次：未启用的电脑在客户端不会收到"状态改变"，否则会变成看不见的障碍物
	SetActorHiddenInGame(!bEnabled);
	SetActorEnableCollision(bEnabled);
	SetMaterialByName(*Screen, bSwitchedOff ? TEXT("Ink") : bCompleted ? TEXT("ScreenDone") : TEXT("Screen"));
	ScreenLight->SetVisibility(!bSwitchedOff);
	ScreenLight->SetLightColor(bCompleted ? FLinearColor(0.10f, 1.f, 0.30f) : FLinearColor(0.15f, 0.50f, 1.f));
	if (IsEnabledForMatch() && !bCompleted)
	{
		if (!Fan->IsPlaying())
		{
			Fan->SetSound(IVFeedback::LoadSound(TEXT("Fan")));
			Fan->Play();
		}
	}
	else
	{
		Fan->Stop();
	}
}

bool AIVComputerTerminal::CanInteract(const AIVCharacterBase& Character) const
{
	const AIVGameState* State = GetWorld()->GetGameState<AIVGameState>();
	return IsEnabledForMatch() && !bCompleted && State && State->IsPlayPhase() && Character.IsA<AIVStudentCharacter>();
}

float AIVComputerTerminal::GetInteractSeconds(const AIVCharacterBase& Character) const
{
	return UIVMatchConfig::Get(this).DecodeSeconds;
}

float AIVComputerTerminal::GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const
{
	const AIVStudentCharacter* Student = CastChecked<AIVStudentCharacter>(&Character);
	if (Student->GetCalibration()->IsPaused())
	{
		return 0.f;
	}
	const TArray<float>& Efficiency = UIVMatchConfig::Get(this).CoopEfficiency;
	const float Coop = Efficiency.IsEmpty() ? 1.f : Efficiency[FMath::Clamp(NumParticipants, 1, Efficiency.Num()) - 1];
	return Coop * Student->GetRoleData().DecodeRate;
}

void AIVComputerTerminal::OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants)
{
	bCompleted = true;
	OnRep_State();

	TArray<AIVPlayerState*> Contributors;
	for (const AIVCharacterBase* Character : Participants)
	{
		if (AIVPlayerState* State = Character->GetPlayerState<AIVPlayerState>())
		{
			Contributors.Add(State);
		}
	}
	if (AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
	{
		GameMode->HandleTerminalCompleted(this, Contributors);
	}
}
