#include "Characters/IVEffectsComponent.h"

#include "Abilities/IVAbilities.h"
#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "UI/IVUIKit.h"

const FName UIVEffectsComponent::MeshTag = TEXT("IVEffect");

namespace
{
	constexpr float GhostSeconds = 0.38f;
	constexpr double GhostInterval = 0.09;

	/** 颜色和透明度走 custom primitive data，不用给每个模型建一份材质。 */
	void Paint(UPrimitiveComponent& Mesh, const FLinearColor& Color, float Alpha)
	{
		Mesh.SetCustomPrimitiveDataVector4(0, FVector4(Color.R, Color.G, Color.B, FMath::Clamp(Alpha, 0.f, 1.f)));
	}

	/** 离地一点点，不和地板、地毯重叠闪烁。 */
	FVector GetFloor(const ACharacter& Character, double Above = 4.0)
	{
		return Character.GetActorLocation() - FVector(0.0, 0.0, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Above);
	}

	float EaseOut(float Alpha) { return 1.f - FMath::Square(1.f - Alpha); }

	FVector TeacherMouth(const AIVCharacterBase& Teacher)
	{
		return Teacher.GetMesh()->GetBoneLocation(TEXT("head")) + FVector::UpVector * 12.0
			+ Teacher.GetActorForwardVector() * 29.0;
	}

	FQuat ViewRotation(const UWorld* World)
	{
		FVector Location;
		FRotator Rotation = FRotator::ZeroRotator;
		if (const APlayerController* Viewer = World->GetFirstPlayerController())
		{
			Viewer->GetPlayerViewPoint(Location, Rotation);
		}
		return Rotation.Quaternion();
	}

	UMaterialInterface* LoadFx(const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/IVI/Art/%s.%s"), Name, Name));
	}
}

UIVEffectsComponent::UIVEffectsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;	// 动作和移动都算完以后，残影才对得上
}

void UIVEffectsComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->IsA<AIVTeacherCharacter>() && GetNetMode() != NM_DedicatedServer)
	{
		for (const TCHAR* Name : { TEXT("FxBolt"), TEXT("FxHash"), TEXT("FxBang"), TEXT("FxSwear") })
		{
			Preloaded.Add(IVFeedback::LoadMesh(Name));
		}
		Preloaded.Add(IVFeedback::LoadSound(TEXT("RollWhistle")));
		Preloaded.Add(IVFeedback::LoadSound(TEXT("TeacherScold")));
	}
	for (const TCHAR* Name : { TEXT("FxRing"), TEXT("FxFan"), TEXT("FxArc"), TEXT("FxOrb"), TEXT("FxBubble"), TEXT("FxStreak"), TEXT("FxChevron"), TEXT("FxPillar"), TEXT("StunRing"), TEXT("StunStar") })
	{
		Preloaded.Add(IVFeedback::LoadMesh(Name));
	}
	for (const TCHAR* Name : { TEXT("M_FxRim"), TEXT("M_FxOutline") })
	{
		Preloaded.Add(LoadFx(Name));
	}
}

AIVCharacterBase& UIVEffectsComponent::GetCharacter() const
{
	return *CastChecked<AIVCharacterBase>(GetOwner());
}

UStaticMeshComponent* UIVEffectsComponent::MakeMesh(const TCHAR* Name)
{
	UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Mesh->SetStaticMesh(IVFeedback::LoadMesh(Name));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);
	Mesh->ComponentTags.Add(MeshTag);
	Mesh->SetUsingAbsoluteLocation(true);
	Mesh->SetUsingAbsoluteRotation(true);
	Mesh->SetUsingAbsoluteScale(true);
	Mesh->SetupAttachment(GetOwner()->GetRootComponent());
	Mesh->SetVisibility(false);
	Mesh->RegisterComponent();
	return Mesh;
}

void UIVEffectsComponent::AddPiece(const TCHAR* MeshName, float Seconds, float Delay, FUpdate Update)
{
	FPiece& Piece = Pieces.AddDefaulted_GetRef();
	Piece.Mesh = MakeMesh(MeshName);
	Piece.Start = GetWorld()->GetTimeSeconds() + Delay;
	Piece.Seconds = Seconds;
	Piece.Update = MoveTemp(Update);
}

UStaticMeshComponent* UIVEffectsComponent::Keep(FName Key, const TCHAR* MeshName, bool bShow)
{
	TObjectPtr<UStaticMeshComponent>* Known = Kept.Find(Key);
	if (!bShow)
	{
		if (Known)
		{
			(*Known)->SetVisibility(false);
		}
		return nullptr;
	}
	UStaticMeshComponent* Mesh = Known ? Known->Get() : Kept.Add(Key, MakeMesh(MeshName)).Get();
	Mesh->SetVisibility(true);
	return Mesh;
}

void UIVEffectsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const double Now = GetWorld()->GetTimeSeconds();
	Pieces.RemoveAll([Now](FPiece& Piece)
	{
		UStaticMeshComponent* Mesh = Piece.Mesh.Get();
		const float Age = static_cast<float>((Now - Piece.Start) / Piece.Seconds);
		if (!Mesh || Age >= 1.f)
		{
			if (Mesh)
			{
				Mesh->DestroyComponent();
			}
			return true;
		}
		Mesh->SetVisibility(Age >= 0.f);
		if (Age >= 0.f)
		{
			Piece.Update(*Mesh, Age);
		}
		return false;
	});
	Ghosts.RemoveAll([Now](const FGhost& Ghost)
	{
		UPoseableMeshComponent* Mesh = Ghost.Mesh.Get();
		const float Age = static_cast<float>(Now - Ghost.Start) / GhostSeconds;
		if (Mesh && Age < 1.f)
		{
			Paint(*Mesh, IVUI::Orange, 0.55f * (1.f - Age));
			return false;
		}
		if (Mesh)
		{
			Mesh->DestroyComponent();
		}
		return true;
	});
	Outlines.RemoveAll([Now](const FOutline& Outline)
	{
		AIVStudentCharacter* Student = Outline.Student.Get();
		if (Student && Now < Outline.EndTime)
		{
			return false;
		}
		if (Student)
		{
			Student->GetMesh()->SetOverlayMaterial(nullptr);
		}
		return true;
	});
	TickState();
	TickAimFan();
	TickRulerTrail();
}

int32 UIVEffectsComponent::GetNumVisible() const
{
	int32 Count = Ghosts.Num() + Outlines.Num();
	for (const FPiece& Piece : Pieces)
	{
		Count += Piece.Mesh.IsValid() && Piece.Mesh->IsVisible() ? 1 : 0;
	}
	for (const auto& [Key, Mesh] : Kept)
	{
		Count += Mesh->IsVisible() ? 1 : 0;
	}
	return Count;
}

// ---------------------------------------------------------------- 放出的一瞬间

void UIVEffectsComponent::WhistleBolts()
{
	// Two overlapping flashes in the viewer's plane, with depth testing against scenery.
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const double Angle = FMath::DegreesToRadians(-110.0 + 44.0 * (Index % 6) + (Index >= 6 ? 16.0 : 0.0));
		const double Size = (Index % 2 ? 0.94 : 1.22) * (Index >= 6 ? 0.85 : 1.0);
		AddPiece(TEXT("FxBolt"), 0.42f, Index < 6 ? 0.20f : 0.49f, [this, Angle, Size](UStaticMeshComponent& Mesh, float Age)
		{
			const FQuat Facing = ViewRotation(GetWorld()) * FQuat(FVector::ForwardVector, Angle);
			const FVector Center = GetCharacter().GetMesh()->GetBoneLocation(TEXT("head")) + FVector::UpVector * 23.0;
			const double Burst = EaseOut(Age);
			Mesh.SetWorldLocationAndRotation(Center + Facing.GetUpVector() * (48.0 + 75.0 * Burst), Facing);
			Mesh.SetWorldScale3D(FVector(Size * FMath::Min(1.f, Age * 8.f + 0.15f) * (1.0 - 0.42 * Burst)));
			Paint(Mesh, FLinearColor::White, 1.f - Age * Age * Age);
		});
	}
}

void UIVEffectsComponent::ScoldMarks(const FVector& Mouth, const FVector& Aim)
{
	const auto* Skill = GetDefault<UIVAbility_NoRunning>();
	const TCHAR* Marks[] = { TEXT("FxBang"), TEXT("FxHash"), TEXT("FxSwear") };
	for (int32 Index = 0; Index < 21; ++Index)
	{
		const double Lane = ((Index * 5) % 7 - 3) / 3.0;
		const FVector Ray = Aim.RotateAngleAxis(Lane * Skill->HalfAngleDegrees, FVector::UpVector);
		const double Phase = Index * 2.4;
		const float Delay = 0.18f + Index * 0.055f;
		const FLinearColor Ink = Index % 3 == 0 ? FLinearColor::White : (Index % 3 == 1 ? IVUI::Orange : IVUI::Coral);
		const FVector End = GetCharacter().GetActorLocation() + Ray * Skill->Range
			+ FVector::UpVector * (36.0 + 55.0 * FMath::Sin(Phase));
		AddPiece(Marks[Index % 3], 0.68f, Delay, [this, End, Phase, Ink, Start = Mouth, bLaunched = false](UStaticMeshComponent& Mesh, float Age) mutable
		{
			// Follow the animated head until emission, then keep the original cast direction.
			if (!bLaunched)
			{
				Start = TeacherMouth(GetCharacter());
				bLaunched = true;
			}
			const double Travel = Age * (1.35 - 0.35 * Age);
			const double Lift = FMath::Sin(PI * Travel) * (55.0 + 48.0 * FMath::Sin(Phase + 6.0 * Travel));
			const FVector Place = FMath::Lerp(Start, End, Travel) + FVector::UpVector * Lift;
			const FQuat Facing = ViewRotation(GetWorld()) * FQuat(FVector::ForwardVector, 0.45 * FMath::Sin(Phase + Age * 9.0));
			Mesh.SetWorldLocationAndRotation(Place, Facing);
			Mesh.SetWorldScale3D(FVector((0.65 + 1.98 * Travel) * (1.0 + 0.15 * FMath::Cos(Phase))));
			Paint(Mesh, Ink, FMath::Min(1.f, (1.f - Age) * 4.f));
		});
	}
}

void UIVEffectsComponent::PlayAbility(uint8 Slot, AIVStudentCharacter* Target)
{
	const AIVCharacterBase& Character = GetCharacter();
	const FVector Floor = GetFloor(Character);
	if (Character.IsA<AIVTeacherCharacter>())
	{
		if (GetNetMode() == NM_DedicatedServer)
		{
			return;
		}
		if (Slot == 0)
		{
			// 点名：三圈光从脚下扫过整个范围
			const double Radius = GetDefault<UIVAbility_RollCall>()->Radius;
			IVFeedback::PlayAt(Character, TEXT("RollWhistle"), Radius, 0.78f);
			WhistleBolts();
			for (int32 Index = 0; Index < 3; ++Index)
			{
				AddPiece(TEXT("FxRing"), 1.1f, Index * 0.2f, [Floor, Radius, Index](UStaticMeshComponent& Mesh, float Age)
				{
					const double Scale = Radius * EaseOut(Age) / 100.0;
					Mesh.SetWorldLocation(Floor + FVector(0.0, 0.0, Index * 2.0));
					Mesh.SetWorldScale3D(FVector(FMath::Max(Scale, 0.1), FMath::Max(Scale, 0.1), 1.0));
					Paint(Mesh, IVUI::Coral, 0.75f * (1.f - Age));
				});
			}
		}
		else if (Slot == 1)
		{
			// 不准跑：红色声波从嘴边冲向学生
			const FVector Mouth = TeacherMouth(Character);
			const float Range = GetDefault<UIVAbility_NoRunning>()->Range;
			IVFeedback::PlayAt(Character, TEXT("TeacherScold"), Range, 1.f);
			const FVector Way = Target ? Target->GetActorLocation() - Mouth : Character.GetActorForwardVector() * Range;
			ScoldMarks(Mouth, Character.GetActorForwardVector());
			const FRotator Facing(0.0, Way.Rotation().Yaw, 0.0);
			for (int32 Index = 0; Index < 5; ++Index)
			{
				AddPiece(TEXT("FxArc"), 0.45f, Index * 0.08f, [Mouth, Way, Facing](UStaticMeshComponent& Mesh, float Age)
				{
					const double Reach = FMath::Lerp(60.0, Way.Size2D(), static_cast<double>(EaseOut(Age)));
					Mesh.SetWorldLocationAndRotation(Mouth + FVector(0.0, 0.0, Way.Z * Age), Facing);
					Mesh.SetWorldScale3D(FVector(Reach / 100.0, Reach / 100.0, 1.0 + 2.0 * Age));
					Paint(Mesh, IVUI::Coral, 0.9f * (1.f - Age * Age));
				});
			}
		}
		return;
	}
	const TWeakObjectPtr<const AIVCharacterBase> Self = &Character;
	if (Target)
	{
		// 掩护：一串青色的光飞到队友身上
		const TWeakObjectPtr<const AIVStudentCharacter> Friend = Target;
		for (int32 Index = 0; Index < 16; ++Index)
		{
			AddPiece(TEXT("FxOrb"), 0.55f, Index * 0.018f, [Self, Friend, Index](UStaticMeshComponent& Mesh, float Age)
			{
				if (!Self.IsValid() || !Friend.IsValid())
				{
					return;
				}
				const FVector Place = FMath::Lerp(Self->GetActorLocation(), Friend->GetActorLocation(), static_cast<double>(FMath::SmoothStep(0.f, 1.f, Age)));
				Mesh.SetWorldLocation(Place + FVector(0.0, 0.0, 30.0 + 110.0 * FMath::Sin(Age * UE_PI)));
				Mesh.SetWorldScale3D(FVector(0.13 * (1.0 - Index / 18.0)));
				Paint(Mesh, IVUI::Teal, 0.95f);
			});
		}
		return;
	}
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Character);
	if (Student && Student->GetMoveName(TEXT("Run")) == TEXT("Athlete_Run"))
	{
		// 冲刺：脚下爆开一圈橙光，碎片往四周飞
		AddPiece(TEXT("FxRing"), 0.45f, 0.f, [Floor](UStaticMeshComponent& Mesh, float Age)
		{
			Mesh.SetWorldLocation(Floor);
			Mesh.SetWorldScale3D(FVector(0.2 + 1.7 * EaseOut(Age)));
			Paint(Mesh, IVUI::Orange, 1.f - Age);
		});
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const FRotator Out(20.0 + 25.0 * (Index % 3), Index * 36.0, 0.0);
			AddPiece(TEXT("FxStreak"), 0.4f, 0.f, [Floor, Out](UStaticMeshComponent& Mesh, float Age)
			{
				Mesh.SetWorldLocationAndRotation(Floor + FVector(0.0, 0.0, 20.0) + Out.Vector() * (25.0 + 130.0 * EaseOut(Age)), Out);
				Mesh.SetWorldScale3D(FVector(0.6 * (1.0 - Age), 1.6, 1.6));
				Paint(Mesh, IVUI::Orange, 1.f - Age);
			});
		}
	}
}

void UIVEffectsComponent::Outline(AIVStudentCharacter& Student, float Seconds)
{
	Student.GetMesh()->SetOverlayMaterial(LoadFx(TEXT("M_FxOutline")));
	const double EndTime = GetWorld()->GetTimeSeconds() + Seconds;
	if (FOutline* Known = Outlines.FindByPredicate([&Student](const FOutline& Outline) { return Outline.Student.Get() == &Student; }))
	{
		Known->EndTime = EndTime;
	}
	else
	{
		Outlines.Add({ &Student, EndTime });
	}
	const TWeakObjectPtr<const AIVStudentCharacter> Who = &Student;
	AddPiece(TEXT("FxPillar"), Seconds, 0.f, [Who](UStaticMeshComponent& Mesh, float Age)
	{
		if (Who.IsValid())
		{
			Mesh.SetWorldLocation(GetFloor(*Who));
			Mesh.SetWorldScale3D(FVector(0.4, 0.4, 1.0));
			Paint(Mesh, IVUI::Coral, 0.7f * FMath::Min(1.f, (1.f - Age) * 4.f));
		}
	});
}

// ---------------------------------------------------------------- 持续的状态

void UIVEffectsComponent::AddGhost()
{
	USkeletalMeshComponent* Body = GetCharacter().GetMesh();
	UMaterialInterface* Material = LoadFx(TEXT("M_FxRim"));
	if (!Body->GetSkeletalMeshAsset() || !Material)
	{
		return;
	}
	UPoseableMeshComponent* Ghost = NewObject<UPoseableMeshComponent>(GetOwner(), NAME_None, RF_Transient);
	Ghost->SetSkinnedAssetAndUpdate(Body->GetSkeletalMeshAsset());
	Ghost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ghost->SetCastShadow(false);
	Ghost->ComponentTags.Add(MeshTag);
	Ghost->SetUsingAbsoluteLocation(true);
	Ghost->SetUsingAbsoluteRotation(true);
	Ghost->SetUsingAbsoluteScale(true);
	Ghost->SetupAttachment(GetOwner()->GetRootComponent());
	Ghost->SetWorldTransform(Body->GetComponentTransform());
	Ghost->RegisterComponent();
	Ghost->SetWorldTransform(Body->GetComponentTransform());
	Ghost->CopyPoseFromSkeletalComponent(Body);
	for (int32 Index = 0; Index < Ghost->GetNumMaterials(); ++Index)
	{
		Ghost->SetMaterial(Index, Material);
	}
	Paint(*Ghost, IVUI::Orange, 0.55f);
	Ghosts.Add({ Ghost, GetWorld()->GetTimeSeconds() });
}

void UIVEffectsComponent::TickState()
{
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(GetOwner());
	if (!Student)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Floor = GetFloor(*Student);
	const bool bActive = Student->GetStatus()->IsActive();
	TickFaintStars(*Student);

	// 被"不准跑"点中：脚下两圈红光，一圈往里缩
	const bool bSlowed = bActive && Student->HasSpeedReason(EIVSpeedReason::Slowed);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(Index ? TEXT("Slow1") : TEXT("Slow0"), TEXT("FxRing"), bSlowed))
		{
			const float Phase = Index ? static_cast<float>(FMath::Fmod(Now, 0.7) / 0.7) : 0.f;
			Mesh->SetWorldLocation(Floor + FVector(0.0, 0.0, Index));
			Mesh->SetWorldScale3D(FVector(0.75 - 0.5 * Phase));
			Paint(*Mesh, IVUI::Coral, Index ? Phase : 0.95f);
		}
	}

	// 掩护：身上的护罩，脚边往前跑的箭头
	const bool bCovered = bActive && Student->HasSpeedReason(EIVSpeedReason::Cover);
	if (UStaticMeshComponent* Mesh = Keep(TEXT("Shield"), TEXT("FxBubble"), bCovered))
	{
		const float Left = Student->GetSpeedReasonRatio();
		Mesh->SetWorldLocation(Student->GetActorLocation() + FVector(0.0, 0.0, 8.0));
		Mesh->SetWorldScale3D(FVector(0.85, 0.85, 1.12) * (1.0 + 0.02 * FMath::Sin(Now * 9.0)));
		Paint(*Mesh, IVUI::Teal, 0.42f * FMath::Min(1.f, Left * 5.f));
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(*FString::Printf(TEXT("Arrow%d"), Index), TEXT("FxChevron"), bCovered))
		{
			const double Phase = FMath::Fmod(Now * 1.6 + Index / 3.0, 1.0);
			Mesh->SetWorldLocationAndRotation(Floor + Student->GetActorForwardVector() * FMath::Lerp(-130.0, 60.0, Phase), FRotator(0.0, Student->GetActorRotation().Yaw, 0.0));
			Mesh->SetWorldScale3D(FVector(1.0));
			Paint(*Mesh, IVUI::Teal, static_cast<float>(FMath::Sin(Phase * UE_DOUBLE_PI)));
		}
	}

	// 冲刺：残影和身后的速度线
	const bool bSprinting = bActive && Student->HasSpeedReason(EIVSpeedReason::Sprint) && Student->GetVelocity().SizeSquared2D() > FMath::Square(150.0);
	if (bSprinting && Now >= NextGhostTime)
	{
		NextGhostTime = Now + GhostInterval;
		AddGhost();
	}
	for (int32 Index = 0; Index < 6; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(*FString::Printf(TEXT("Speed%d"), Index), TEXT("FxStreak"), bSprinting))
		{
			const double Phase = FMath::Fmod(Now * 2.4 + Index * 0.37, 1.0);
			const FVector Back = -Student->GetVelocity().GetSafeNormal2D();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Back);
			const double Angle = Index * UE_DOUBLE_TWO_PI / 6.0;
			Mesh->SetWorldLocationAndRotation(Student->GetActorLocation() + Side * 42.0 * FMath::Cos(Angle) + FVector(0.0, 0.0, 55.0 * FMath::Sin(Angle)) + Back * (20.0 + 130.0 * Phase), Back.Rotation());
			Mesh->SetWorldScale3D(FVector(0.9, 0.8, 0.8));
			Paint(*Mesh, IVUI::Orange, static_cast<float>(FMath::Sin(Phase * UE_DOUBLE_PI)));
		}
	}

	// 专注：头上每颗光球是一次放大的校准。只有学生看得到，不然老师会知道谁在破解
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const AIVPlayerState* ViewerState = Viewer ? Viewer->GetPlayerState<AIVPlayerState>() : nullptr;
	const int32 Orbs = bActive && ViewerState && ViewerState->GetTeam() == EIVTeam::Student ? Student->GetCalibration()->GetFocusCharges() : 0;
	const FVector Head = Student->GetMesh()->GetBoneLocation(TEXT("head")) + FVector(0.0, 0.0, 78.0);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(*FString::Printf(TEXT("Focus%d"), Index), TEXT("FxOrb"), Index < Orbs))
		{
			const double Angle = Now * 2.6 + Index * UE_DOUBLE_TWO_PI / 3.0;
			Mesh->SetWorldLocation(Head + FVector(FMath::Cos(Angle) * 32.0, FMath::Sin(Angle) * 32.0, 4.0 * FMath::Sin(Now * 4.0 + Index)));
			Mesh->SetWorldScale3D(FVector(0.085));
			Paint(*Mesh, IVUI::Sky, 1.f);
		}
	}
}

void UIVEffectsComponent::PlayThud(const FVector& Place)
{
	AddPiece(TEXT("FxRing"), 0.55f, 0.f, [Place](UStaticMeshComponent& Mesh, float Age)
	{
		Mesh.SetWorldLocation(Place + FVector(0.0, 0.0, 4.0));
		Mesh.SetWorldScale3D(FVector(0.25 + 0.6 * EaseOut(Age)));
		Paint(Mesh, FLinearColor(0.75f, 0.68f, 0.55f), 0.55f * (1.f - Age));
	});
}

void UIVEffectsComponent::TickFaintStars(const AIVStudentCharacter& Student)
{
	constexpr float CollapseStars = 0.5f;
	constexpr float CollapseStarsEnd = 12.f;	// 之后静静趴着
	constexpr float FinisherFall = 6.48f;
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const float Collapse = Student.GetCollapseTime();
	const float Finisher = Match && Student.IsInFinisher() ? Match->GetFinisherTime() : -1.f;
	if (Finisher >= FinisherFall && !bThudded)
	{
		bThudded = true;
		PlayThud(FVector(Student.GetActorLocation().X, Student.GetActorLocation().Y, Match->GetFinisher().Floor));
	}
	const bool bShow = (Collapse >= CollapseStars && Collapse < CollapseStarsEnd) || Finisher >= FinisherFall - 0.55f;
	const double Now = GetWorld()->GetTimeSeconds();
	// 头歪着也要在头的正上方：先找到头的中心
	const FTransform Bone = Student.GetMesh()->GetSocketTransform(TEXT("head"));
	const FVector Center = Bone.GetLocation() + Bone.GetUnitAxis(EAxis::X) * 20.0 + FVector(0.0, 0.0, 42.0);
	if (UStaticMeshComponent* Mesh = Keep(TEXT("FaintRing"), TEXT("StunRing"), bShow))
	{
		Mesh->SetWorldLocationAndRotation(Center, FRotator(0.0, FMath::Fmod(Now * 260.0, 360.0), 0.0));
		Mesh->SetWorldScale3D(FVector(0.75));
	}
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(*FString::Printf(TEXT("Faint%d"), Index), TEXT("StunStar"), bShow))
		{
			const FVector Out = FRotator(0.0, FMath::Fmod(Now * 260.0, 360.0) + 120.0 * Index, 0.0).Vector() * 33.0;
			Mesh->SetWorldLocationAndRotation(Center + Out + FVector(0.0, 0.0, 3.0 * FMath::Sin(Now * 7.0 + Index * 2.1)), FRotator(0.0, Now * 200.0 + 40.0 * Index, 0.0));
			Mesh->SetWorldScale3D(FVector(0.75));
		}
	}
}

void UIVEffectsComponent::TickRulerTrail()
{
	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(GetOwner());
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	if (!Teacher || !Match)
	{
		return;
	}
	const float Time = Teacher->IsInFinisher() ? Match->GetFinisherTime() : -1.f;
	const bool bShow = Time > 4.72f && Time < 5.62f;
	constexpr int32 TrailPieces = 5;
	for (int32 Index = 0; Index < TrailPieces; ++Index)
	{
		if (UStaticMeshComponent* Mesh = Keep(*FString::Printf(TEXT("Trail%d"), Index), TEXT("FxArc"), bShow))
		{
			// 老师往自己的左边转，光拖在右边
			const FVector Hand = Teacher->GetMesh()->GetBoneLocation(TEXT("hand_r"));
			const double Yaw = (Hand - Teacher->GetActorLocation()).Rotation().Yaw + 14.0 + Index * 24.0;
			Mesh->SetWorldLocationAndRotation(FVector(Teacher->GetActorLocation().X, Teacher->GetActorLocation().Y, Hand.Z - Index * 2.0), FRotator(0.0, Yaw, 0.0));
			Mesh->SetWorldScale3D(FVector(0.86, 0.86, 0.5));
			Paint(*Mesh, IVUI::Lamp, 0.6f * (1.f - Index / static_cast<float>(TrailPieces)) * FMath::Min(1.f, (5.62f - Time) * 8.f));
		}
	}
}

void UIVEffectsComponent::TickAimFan()
{
	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(GetOwner());
	if (!Teacher || !Teacher->IsLocallyControlled())
	{
		return;
	}
	if (UStaticMeshComponent* Mesh = Keep(TEXT("Fan"), TEXT("FxFan"), Teacher->GetAimSlot() != INDEX_NONE))
	{
		// 模型是半径 100、左右各 15 度的扇形，和 UIVAbility_NoRunning 的默认值一致
		const double Scale = GetDefault<UIVAbility_NoRunning>()->Range / 100.0;
		Mesh->SetWorldLocationAndRotation(GetFloor(*Teacher), FRotator(0.0, Teacher->GetActorRotation().Yaw, 0.0));
		Mesh->SetWorldScale3D(FVector(Scale, Scale, 1.0));
		const bool bHit = Teacher->GetAimTarget() != nullptr;
		Paint(*Mesh, bHit ? IVUI::Coral : FLinearColor(0.9f, 0.95f, 1.f), bHit ? 0.75f : 0.4f);
	}
}
