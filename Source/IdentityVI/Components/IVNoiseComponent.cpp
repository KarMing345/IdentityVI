#include "Components/IVNoiseComponent.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameMode.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UIVNoiseComponent::UIVNoiseComponent()
{
	SetIsReplicatedByDefault(true);
}

void UIVNoiseComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UIVNoiseComponent, ReplicatedNoise, COND_OwnerOnly);
}

void UIVNoiseComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(TickTimer, this, &UIVNoiseComponent::TickNoise, TickInterval, true);
	}
}

void UIVNoiseComponent::TickNoise()
{
	const AIVStudentCharacter* Student = CastChecked<AIVStudentCharacter>(GetOwner());
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	// 比蹲走还慢就不算跑
	const bool bRunning = Student->GetStatus()->IsActive() && !Student->bIsCrouched
		&& Student->GetVelocity().SizeSquared2D() > FMath::Square(static_cast<double>(Config.StudentCrouchSpeed));
	AddNoise((bRunning ? Config.NoiseRunPerSecond : -Config.NoiseDecayPerSecond) * TickInterval);
}

void UIVNoiseComponent::AddNoise(float Amount)
{
	// 老师已经在附近时不再累积，避免双重惩罚
	if (Amount > 0.f && IsTeacherNearby())
	{
		return;
	}
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	Noise = FMath::Clamp(Noise + Amount, 0.f, Config.NoiseMax);
	if (Noise >= Config.NoiseMax)
	{
		Noise = 0.f;
		if (const AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>())
		{
			GameMode->RevealToTeacher(GetOwner()->GetActorLocation(), Config.NoiseRevealSeconds, EIVRevealReason::Noise);
		}
	}
	ReplicatedNoise = static_cast<uint8>(FMath::RoundToInt(Noise / Config.NoiseMax * 255.f));
}

bool UIVNoiseComponent::IsTeacherNearby() const
{
	const AIVGameMode* GameMode = GetWorld()->GetAuthGameMode<AIVGameMode>();
	const AIVTeacherCharacter* Teacher = GameMode ? GameMode->GetTeacher() : nullptr;
	return Teacher && Teacher->GetDistanceTo(GetOwner()) < UIVMatchConfig::Get(this).NoiseSuppressRadius;
}
