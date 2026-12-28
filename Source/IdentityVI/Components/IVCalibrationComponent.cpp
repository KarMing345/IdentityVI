#include "Components/IVCalibrationComponent.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameMode.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Interactables/IVComputerTerminal.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UIVCalibrationComponent::UIVCalibrationComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVCalibrationComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(TickTimer, this, &UIVCalibrationComponent::TickServer, TickInterval, true);
	}
}

void UIVCalibrationComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UIVCalibrationComponent, FocusCharges);
}

AIVStudentCharacter& UIVCalibrationComponent::GetStudent() const
{
	return *CastChecked<AIVStudentCharacter>(GetOwner());
}

// ---------------------------------------------------------------- 本地

float UIVCalibrationComponent::GetPointer() const
{
	return FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - LocalStartTime) / Duration, 0.f, 1.f);
}

void UIVCalibrationComponent::Submit()
{
	if (bLocalActive)
	{
		bLocalActive = false;
		ServerSubmit(GetPointer());
	}
}

void UIVCalibrationComponent::ClientStart_Implementation(float InZoneStart, float InZoneSize, float InDuration)
{
	ZoneStart = InZoneStart;
	ZoneSize = InZoneSize;
	Duration = InDuration;
	LocalStartTime = GetWorld()->GetTimeSeconds();
	bLocalActive = true;
}

void UIVCalibrationComponent::ClientFinish_Implementation(EIVCalibrationResult Result)
{
	bLocalActive = false;
	LastResult = Result;
	LastResultTime = GetWorld()->GetTimeSeconds();
}

// ---------------------------------------------------------------- 服务器

bool UIVCalibrationComponent::IsPaused() const
{
	return GetWorld()->GetTimeSeconds() < PausedUntil;
}

void UIVCalibrationComponent::ScheduleNext()
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	NextTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(Config.CalibrationMinInterval, Config.CalibrationMaxInterval);
}

void UIVCalibrationComponent::TickServer()
{
	const UIVInteractableComponent* Target = GetStudent().GetInteraction()->GetActiveTarget();
	AIVComputerTerminal* Current = Target ? Cast<AIVComputerTerminal>(Target->GetOwner()) : nullptr;
	if (Current != Terminal)
	{
		if (bPending)
		{
			// 自己走开逃避算失败；电脑刚好完成、自动关掉、或被老师打断则不罚
			const bool bDodged = IsValid(Terminal) && !Terminal->IsCompleted() && Terminal->IsEnabledForMatch() && GetStudent().GetStatus()->IsActive();
			Resolve(bDodged ? EIVCalibrationResult::Failed : EIVCalibrationResult::None);
		}
		Terminal = Current;
		ScheduleNext();
		return;
	}
	if (!Terminal)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (bPending)
	{
		if (Now > Deadline)
		{
			Resolve(EIVCalibrationResult::Failed);
		}
	}
	else if (Now >= NextTime)
	{
		const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
		ZoneSize = Config.CalibrationZoneSize;
		if (FocusCharges > 0)
		{
			--FocusCharges;
			ZoneSize *= 2.f;
		}
		// 不出现在最前面，留出反应时间
		ZoneStart = FMath::FRandRange(0.4f, 0.95f - ZoneSize);
		Duration = Config.CalibrationSeconds;
		constexpr double NetworkGrace = 0.6;
		Deadline = Now + Duration + NetworkGrace;
		bPending = true;
		ClientStart(ZoneStart, ZoneSize, Duration);
	}
}

void UIVCalibrationComponent::ServerSubmit_Implementation(float Pointer)
{
	if (!bPending)
	{
		return;
	}
	const float DistanceToCenter = FMath::Abs(Pointer - (ZoneStart + ZoneSize * 0.5f));
	if (!FMath::IsFinite(Pointer) || DistanceToCenter > ZoneSize * 0.5f)
	{
		Resolve(EIVCalibrationResult::Failed);
	}
	else
	{
		Resolve(DistanceToCenter <= ZoneSize * 0.5f * PerfectRatio ? EIVCalibrationResult::Perfect : EIVCalibrationResult::Normal);
	}
}

void UIVCalibrationComponent::Resolve(EIVCalibrationResult Result)
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	bPending = false;
	ScheduleNext();
	ClientFinish(Result);
	if (!IsValid(Terminal))
	{
		return;
	}
	if (Result == EIVCalibrationResult::Perfect)
	{
		Terminal->GetInteractable()->AddProgress(Config.CalibrationPerfectBonus);
	}
	else if (Result == EIVCalibrationResult::Failed)
	{
		PausedUntil = GetWorld()->GetTimeSeconds() + Config.CalibrationPauseSeconds;
		Terminal->GetInteractable()->AddProgress(-Config.CalibrationFailPenalty);
		if (const AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
		{
			GameMode->RevealToTeacher(Terminal->GetActorLocation(), Config.CalibrationRevealSeconds, EIVRevealReason::CalibrationFailed);
		}
	}
}
