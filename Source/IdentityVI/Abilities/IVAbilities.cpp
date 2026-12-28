#include "Abilities/IVAbilities.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
	bool CanSee(const AIVCharacterBase& Character, const AIVStudentCharacter& Student)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(IVNoRunningSight), false, &Character);
		Params.AddIgnoredActor(&Student);
		return !Character.GetWorld()->LineTraceTestByChannel(Character.GetPawnViewLocation(), Student.GetActorLocation(), ECC_Visibility, Params);
	}
}

// ---------------------------------------------------------------- 点名

UIVAbility_RollCall::UIVAbility_RollCall()
{
	DisplayName = FText::FromString(TEXT("Roll call"));
	CooldownSeconds = 45.f;
}

void UIVAbility_RollCall::Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const
{
	const AIVGameMode* GameMode = Character.GetWorld()->GetAuthGameMode<AIVGameMode>();
	if (!GameMode)
	{
		return;
	}
	constexpr double MovingSpeedSquared = 50.0 * 50.0;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(Character.GetWorld()))
	{
		// 蹲着或静止的学生不会被发现
		if (Student->GetStatus()->IsActive() && !Student->bIsCrouched && Student->GetVelocity().SizeSquared2D() > MovingSpeedSquared
			&& Student->GetDistanceTo(&Character) <= Radius)
		{
			GameMode->RevealToTeacher(Student->GetActorLocation(), RevealSeconds, EIVRevealReason::RollCall, Student);
		}
	}
}

// ---------------------------------------------------------------- 不准跑

UIVAbility_NoRunning::UIVAbility_NoRunning()
{
	DisplayName = FText::FromString(TEXT("No running!"));
	CooldownSeconds = 25.f;
}

AIVStudentCharacter* UIVAbility_NoRunning::FindTarget(const AIVCharacterBase& Character, bool bAiming) const
{
	const FVector Aim = Character.GetActorForwardVector();
	double BestDot = FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees));
	AIVStudentCharacter* Best = nullptr;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(Character.GetWorld()))
	{
		if (!Student->GetStatus()->IsActive() || Student->GetDistanceTo(&Character) > Range)
		{
			continue;
		}
		const double Dot = FVector::DotProduct(Aim, (Student->GetActorLocation() - Character.GetActorLocation()).GetSafeNormal2D());
		if (Dot < BestDot)
		{
			continue;
		}
		if (CanSee(Character, *Student))
		{
			Best = Student;
			BestDot = Dot;
		}
	}
	return Best;
}

bool UIVAbility_NoRunning::IsTargetAllowed(const AIVCharacterBase& Character, const AIVStudentCharacter& Student) const
{
	constexpr float ExtraRange = 150.f;
	constexpr float ExtraDegrees = 12.f;
	const double Dot = FVector::DotProduct(Character.GetActorForwardVector(), (Student.GetActorLocation() - Character.GetActorLocation()).GetSafeNormal2D());
	return Student.GetStatus()->IsActive() && Student.GetDistanceTo(&Character) <= Range + ExtraRange
		&& Dot >= FMath::Cos(FMath::DegreesToRadians(HalfAngleDegrees + ExtraDegrees)) && CanSee(Character, Student);
}

void UIVAbility_NoRunning::Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const
{
	Target->ApplySpeedModifier(SpeedMultiplier, Seconds, EIVSpeedReason::Slowed);
}

// ---------------------------------------------------------------- 专注

UIVAbility_Focus::UIVAbility_Focus()
{
	DisplayName = FText::FromString(TEXT("Focus"));
	CooldownSeconds = 60.f;
}

void UIVAbility_Focus::Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const
{
	CastChecked<AIVStudentCharacter>(&Character)->GetCalibration()->SetFocusCharges(Charges);
}

// ---------------------------------------------------------------- 冲刺

UIVAbility_Sprint::UIVAbility_Sprint()
{
	DisplayName = FText::FromString(TEXT("Sprint"));
	CooldownSeconds = 50.f;
}

void UIVAbility_Sprint::Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const
{
	Character.ApplySpeedModifier(SpeedMultiplier, Seconds, EIVSpeedReason::Sprint);
}

// ---------------------------------------------------------------- 掩护

UIVAbility_Cover::UIVAbility_Cover()
{
	DisplayName = FText::FromString(TEXT("Cover"));
	CooldownSeconds = 60.f;
}

AIVStudentCharacter* UIVAbility_Cover::FindTarget(const AIVCharacterBase& Character, bool bAiming) const
{
	// 短按选最近的；瞄准时选最靠近镜头方向的
	const FVector Aim = FRotator(0.0, Character.GetBaseAimRotation().Yaw, 0.0).Vector();
	AIVStudentCharacter* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(Character.GetWorld()))
	{
		const double Distance = Student->GetDistanceTo(&Character);
		if (Student == &Character || !Student->GetStatus()->IsActive() || Distance > Radius)
		{
			continue;
		}
		const double Score = bAiming ? -FVector::DotProduct(Aim, (Student->GetActorLocation() - Character.GetActorLocation()).GetSafeNormal2D()) : Distance;
		if (Score < BestScore)
		{
			Best = Student;
			BestScore = Score;
		}
	}
	return Best;
}

bool UIVAbility_Cover::IsTargetAllowed(const AIVCharacterBase& Character, const AIVStudentCharacter& Student) const
{
	constexpr float ExtraRange = 150.f;
	return &Student != &Character && Student.GetStatus()->IsActive() && Student.GetDistanceTo(&Character) <= Radius + ExtraRange;
}

void UIVAbility_Cover::Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const
{
	Target->ApplySpeedModifier(SpeedMultiplier, Seconds, EIVSpeedReason::Cover);
}
