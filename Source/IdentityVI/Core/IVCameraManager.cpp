#include "Core/IVCameraManager.h"

#include "Characters/IVStudentCharacter.h"
#include "Core/IVGameState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Interactables/IVDetentionChair.h"

namespace
{
	// 秒数和 Tools/Art/moves.py 的动作对准
	constexpr float FinisherCuts[] = { 0.3f, 1.5f, 2.3f, 3.9f, 4.5f, 5.4f, 5.9f };
	constexpr float CameraHandHit = 4.15f;
	constexpr float CameraHeadHit = 5.55f;
	constexpr float Fall = 6.48f;
	constexpr float SitDown = 1.92f;
	constexpr float HeadDown = 2.6f;

	double Ease(float From, float To, float Time) { return FMath::SmoothStep(From, To, Time); }

	float Impact(float Time, float Hit, float Strength)
	{
		const float Age = Time - Hit;
		return Age >= 0.f && Age < 0.35f ? Strength * FMath::Square(1.f - Age / 0.35f) : 0.f;
	}

	int32 GetFinisherIndex(float Time)
	{
		int32 Index = -1;
		for (const float Cut : FinisherCuts)
		{
			Index += Time >= Cut;
		}
		return Index;
	}
}

AIVCameraManager::FShot AIVCameraManager::GetFinisherShot(float Time)
{
	switch (GetFinisherIndex(Time))
	{
	case 0:		// 从很低的地方往上看老师，慢慢推近
		return { FMath::Lerp(FVector(-22.0, 64.0, 14.0), FVector(-4.0, 54.0, 18.0), Ease(0.3f, 1.5f, Time)), FVector(103.0, 2.0, 106.0), 66.f };
	case 1:		// 学生背后，长尺指过来
		return { FMath::Lerp(FVector(-104.0, 84.0, 58.0), FVector(-94.0, 78.0, 60.0), Ease(1.5f, 2.3f, Time)), FVector(92.0, 0.0, 96.0), 62.f };
	case 2:		// 沿着尺甩到学生正面
	{
		const double Whip = Ease(2.3f, 2.5f, Time);
		const double Push = Ease(2.5f, 3.9f, Time);
		return { FMath::Lerp(FVector(-94.0, 78.0, 60.0), FMath::Lerp(FVector(130.0, 84.0, 80.0), FVector(118.0, 76.0, 74.0), Push), Whip), FMath::Lerp(FVector(92.0, 0.0, 96.0), FVector(6.0, 0.0, 56.0), Whip), 62.f };
	}
	case 3:		// 手的特写
		return { FVector(56.0, 86.0, 68.0), FVector(26.0, 0.0, 40.0), 52.f };
	case 4:		// 全身，绕半圈
	{
		const double Angle = FMath::DegreesToRadians(FMath::Lerp(-42.0, 48.0, Ease(4.4f, 5.5f, Time)));
		return { FVector(62.0 + 260.0 * FMath::Sin(Angle), 260.0 * FMath::Cos(Angle), 96.0), FVector(62.0, 0.0, 78.0), 66.f };
	}
	case 5:		// 从另一侧拍学生：尺扫过来时不会撞到镜头
		return { FVector(84.0, -122.0, 90.0), FVector(14.0, 0.0, 62.0), 62.f };
	default:	// 学生倒在前面，老师转身收尺；镜头慢慢往后退
		return { FMath::Lerp(FVector(-140.0, 78.0, 70.0), FVector(-178.0, 96.0, 88.0), Ease(5.9f, 7.6f, Time)), FVector(48.0, -14.0, 62.0), 70.f };
	}
}

AIVCameraManager::FShot AIVCameraManager::GetCollapseShot(float Time)
{
	// X = 椅子前面，Y = 椅子的左边（脸最后朝右）
	const double Down = Ease(1.4f, 2.5f, Time);
	const double Back = Ease(2.9f, 4.5f, Time);
	const FVector From = FMath::Lerp(FMath::Lerp(FVector(232.0, -78.0, 132.0), FVector(150.0, -172.0, 100.0), Down), FVector(196.0, -214.0, 136.0), Back);
	return { From, FMath::Lerp(FVector(6.0, 0.0, 137.0), FVector(20.0, -2.0, 62.0), Down), 62.f };
}

void AIVCameraManager::HideBystanders(const FVector& From, const FVector& Look, const AActor& Star)
{
	ShowBystanders();
	for (AIVCharacterBase* Other : TActorRange<AIVCharacterBase>(GetWorld()))
	{
		if (Other != &Star && FMath::PointDistToSegment(Other->GetActorLocation(), From, Look) < 95.f && !PCOwner->HiddenActors.Contains(Other))
		{
			PCOwner->HiddenActors.Add(Other);
			Hidden.Add(Other);
		}
	}
}

void AIVCameraManager::ShowBystanders()
{
	for (const TWeakObjectPtr<AActor>& Actor : Hidden)
	{
		PCOwner->HiddenActors.Remove(Actor.Get());
	}
	Hidden.Reset();
}

void AIVCameraManager::Apply(FTViewTarget& OutVT, const FShot& Shot, float Shake, int32 ShotIndex)
{
	FVector Place = Shot.From;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IVSceneCamera), false);
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	for (const AActor* Chair : TActorRange<AIVDetentionChair>(GetWorld()))
	{
		Params.AddIgnoredActor(Chair);
	}
	if (GetWorld()->SweepSingleByObjectType(Hit, Shot.Look, Shot.From, FQuat::Identity, Solid, FCollisionShape::MakeSphere(10.f), Params) && !Hit.bStartPenetrating)
	{
		Place = Hit.Location;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Jolt(FMath::Sin(Now * 71.0), FMath::Sin(Now * 83.0 + 1.0), FMath::Sin(Now * 97.0 + 2.0));
	FRotator Facing = (Shot.Look - Place).Rotation();
	Facing.Roll = Shake * 1.4 * FMath::Sin(Now * 61.0);
	OutVT.POV.Location = Place + Jolt * Shake * 3.0;
	OutVT.POV.Rotation = Facing;
	OutVT.POV.FOV = Shot.Fov;
	if (ShotIndex != LastShot)
	{
		SetGameCameraCutThisFrame();
	}
	LastShot = ShotIndex;
}

void AIVCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	Super::UpdateViewTarget(OutVT, DeltaTime);
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	if (!Match)
	{
		return;
	}
	const float Time = Match->GetFinisherTime();
	if (Time >= FinisherCuts[0])
	{
		const FIVFinisher& Finisher = Match->GetFinisher();
		const FVector Way = (Finisher.TeacherPlace - Finisher.StudentPlace).GetSafeNormal2D();
		const FTransform Room(FRotationMatrix::MakeFromXZ(Way, FVector::UpVector).ToQuat(), FVector(Finisher.StudentPlace.X, Finisher.StudentPlace.Y, Finisher.Floor));
		FShot Shot = GetFinisherShot(Time);
		// 引擎的 Y 是右边
		Shot.From = Room.TransformPosition(Shot.From * FVector(1.0, -1.0, 1.0));
		Shot.Look = Room.TransformPosition(Shot.Look * FVector(1.0, -1.0, 1.0));
		ShowBystanders();
		const int32 Index = GetFinisherIndex(Time);
		Apply(OutVT, Shot, Impact(Time, CameraHandHit, 1.f) + Impact(Time, CameraHeadHit, 1.7f) + Impact(Time, Fall, 0.6f), Index == 2 ? 1 : Index);	// 甩镜头不算切
		return;
	}
	const AIVStudentCharacter* Student = PCOwner ? PCOwner->GetPawn<AIVStudentCharacter>() : nullptr;
	const float Collapse = Student ? Student->GetCollapseTime() : -1.f;
	const AActor* Chair = Student ? Student->GetAttachParentActor() : nullptr;
	if (Collapse >= 0.f && Chair && OutVT.Target == Student)
	{
		FShot Shot = GetCollapseShot(Collapse);
		const FTransform Room(FRotator(0.0, Chair->GetActorRotation().Yaw, 0.0), Chair->GetActorLocation());
		Shot.From = Room.TransformPosition(Shot.From * FVector(1.0, -1.0, 1.0));
		Shot.Look = Room.TransformPosition(Shot.Look * FVector(1.0, -1.0, 1.0));
		Apply(OutVT, Shot, Impact(Collapse, SitDown, 0.7f) + Impact(Collapse, HeadDown, 0.4f), 100);
		HideBystanders(OutVT.POV.Location, Shot.Look, *Student);
		return;
	}
	ShowBystanders();
	LastShot = -1;
}
