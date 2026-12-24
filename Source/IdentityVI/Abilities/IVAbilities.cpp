#include "Abilities/IVAbilities.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameMode.h"
#include "Engine/World.h"
#include "EngineUtils.h"

// ---------------------------------------------------------------- 点名

UIVAbility_RollCall::UIVAbility_RollCall()
{
	DisplayName = FText::FromString(TEXT("Roll call"));
	CooldownSeconds = 45.f;
}

void UIVAbility_RollCall::Activate(AIVCharacterBase& Character) const
{
	const AIVGameMode* GameMode = Character.GetWorld()->GetAuthGameMode<AIVGameMode>();
	if (!GameMode)
	{
		return;
	}
	constexpr double MovingSpeedSquared = 50.0 * 50.0;
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(Character.GetWorld()))
	{
		// 蹲着或静止的学生不会被发现
		if (Student->GetStatus()->IsActive() && !Student->bIsCrouched && Student->GetVelocity().SizeSquared2D() > MovingSpeedSquared
			&& Student->GetDistanceTo(&Character) <= Radius)
		{
			GameMode->RevealToTeacher(Student->GetActorLocation(), RevealSeconds, EIVRevealReason::RollCall);
		}
	}
}

// ---------------------------------------------------------------- 不准跑

UIVAbility_NoRunning::UIVAbility_NoRunning()
{
	DisplayName = FText::FromString(TEXT("No running!"));
	CooldownSeconds = 25.f;
}

AIVStudentCharacter* UIVAbility_NoRunning::FindTarget(const AIVCharacterBase& Character) const
{
	// 只比较水平方向：第三人称镜头通常略微朝下
	const FVector Aim = FRotator(0.0, Character.GetBaseAimRotation().Yaw, 0.0).Vector();
	const FVector Eyes = Character.GetPawnViewLocation();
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
		FCollisionQueryParams Params(SCENE_QUERY_STAT(IVNoRunningSight), false, &Character);
		Params.AddIgnoredActor(Student);
		if (!Character.GetWorld()->LineTraceTestByChannel(Eyes, Student->GetActorLocation(), ECC_Visibility, Params))
		{
			Best = Student;
			BestDot = Dot;
		}
	}
	return Best;
}

bool UIVAbility_NoRunning::CanActivate(const AIVCharacterBase& Character) const
{
	return FindTarget(Character) != nullptr;	// 没瞄到人就不消耗 CD
}

void UIVAbility_NoRunning::Activate(AIVCharacterBase& Character) const
{
	if (AIVStudentCharacter* Student = FindTarget(Character))
	{
		Student->ApplySpeedModifier(SpeedMultiplier, Seconds);
	}
}

// ---------------------------------------------------------------- 专注

UIVAbility_Focus::UIVAbility_Focus()
{
	DisplayName = FText::FromString(TEXT("Focus"));
	CooldownSeconds = 60.f;
}

void UIVAbility_Focus::Activate(AIVCharacterBase& Character) const
{
	CastChecked<AIVStudentCharacter>(&Character)->GetCalibration()->SetFocusCharges(Charges);
}

// ---------------------------------------------------------------- 冲刺

UIVAbility_Sprint::UIVAbility_Sprint()
{
	DisplayName = FText::FromString(TEXT("Sprint"));
	CooldownSeconds = 50.f;
}

void UIVAbility_Sprint::Activate(AIVCharacterBase& Character) const
{
	Character.ApplySpeedModifier(SpeedMultiplier, Seconds);
}

// ---------------------------------------------------------------- 掩护

UIVAbility_Cover::UIVAbility_Cover()
{
	DisplayName = FText::FromString(TEXT("Cover"));
	CooldownSeconds = 60.f;
}

AIVStudentCharacter* UIVAbility_Cover::FindTarget(const AIVCharacterBase& Character) const
{
	AIVStudentCharacter* Best = nullptr;
	float BestDistance = Radius;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(Character.GetWorld()))
	{
		const float Distance = Student->GetDistanceTo(&Character);
		if (Student != &Character && Student->GetStatus()->IsActive() && Distance <= BestDistance)
		{
			Best = Student;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool UIVAbility_Cover::CanActivate(const AIVCharacterBase& Character) const
{
	return FindTarget(Character) != nullptr;
}

void UIVAbility_Cover::Activate(AIVCharacterBase& Character) const
{
	if (AIVStudentCharacter* Student = FindTarget(Character))
	{
		Student->ApplySpeedModifier(SpeedMultiplier, Seconds);
	}
}
