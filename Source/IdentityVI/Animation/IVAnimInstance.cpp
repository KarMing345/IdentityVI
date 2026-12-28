#include "Animation/IVAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVTypes.h"
#include "Engine/World.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"
#include "Interactables/IVProps.h"

namespace
{
	constexpr float BaseBlendSeconds = 0.16f;
	constexpr float ActionInSeconds = 0.07f;
	constexpr float ActionOutSeconds = 0.18f;
	constexpr float MovingSpeed = 12.f;
	constexpr float RunSpeed = 150.f;

	/** 会移动的动作：速度为 GroundSpeed 时脚不打滑；再快就加快步频，但最多到 MaxRate。 */
	struct FGait
	{
		const TCHAR* Suffix;
		float GroundSpeed;
		float MaxRate;
	};
	const FGait Gaits[] = {
		// GroundSpeed = 2 * reach / (stance * 秒数)，数值见 moves.py
		{ TEXT("SneakWalk"), 128.f, 1.7f },
		{ TEXT("Teacher_Run"), 329.f, 1.4f },
		{ TEXT("Hurt_Run"), 281.f, 1.7f },
		{ TEXT("Hurt_Walk"), 53.f, 2.2f },
		{ TEXT("Run"), 355.f, 1.5f },
		{ TEXT("Walk"), 59.f, 2.2f },
		{ TEXT("Crawl"), 36.f, 1.9f },
	};

	bool IsGait(const FString& Name)
	{
		for (const FGait& Gait : Gaits)
		{
			if (Name.EndsWith(Gait.Suffix))
			{
				return true;
			}
		}
		return false;
	}

	float GetPlayRate(const FString& Name, float Speed, float Scale)
	{
		for (const FGait& Gait : Gaits)
		{
			if (Name.EndsWith(Gait.Suffix))
			{
				return FMath::Clamp(Speed / (Gait.GroundSpeed * FMath::Max(Scale, 0.1f)), 0.5f, Gait.MaxRate);
			}
		}
		return 1.f;
	}

	void Advance(FIVAnimLayer& Layer, float DeltaSeconds)
	{
		if (!Layer.Sequence)
		{
			return;
		}
		const float Length = Layer.Sequence->GetPlayLength();
		Layer.Time += DeltaSeconds;
		Layer.Time = Layer.bLoop ? FMath::Fmod(Layer.Time, Length) : FMath::Min(Layer.Time, Length);
	}

	float Smooth(float Weight) { return FMath::SmoothStep(0.f, 1.f, Weight); }
}

/** 在工作线程上把各层混合成最后的姿势。 */
struct FIVAnimProxy : public FAnimInstanceProxy
{
	using FAnimInstanceProxy::FAnimInstanceProxy;

	TArray<FIVAnimLayer> Base;
	FIVAnimLayer Carry;
	FIVAnimLayer Action;
	float ActionLegWeight = 0.f;
	FVector2f Lean = FVector2f::ZeroVector;
	FVector2f Look = FVector2f::ZeroVector;

	virtual bool Evaluate(FPoseContext& Output) override
	{
		Output.ResetToRefPose();
		for (int32 Index = 0; Index < Base.Num(); ++Index)
		{
			// 最下面一层没有东西可以混，直接用
			const float Weight = Index == 0 ? 1.f : Smooth(Base[Index].Weight);
			Mix(Output, Base[Index], Weight, Weight);
		}
		Mix(Output, Carry, Smooth(Carry.Weight), 0.f);
		const float ActionWeight = Smooth(Action.Weight);
		Mix(Output, Action, ActionWeight, ActionWeight * ActionLegWeight);
		// 角色朝 +Y，右手在 -X
		Turn(Output, TEXT("head"), FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Look.Y)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Look.X)));
		Turn(Output, TEXT("root"), FQuat(FVector::YAxisVector, -FMath::DegreesToRadians(Lean.Y)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Lean.X)));
		return true;
	}

private:
	/** 在模型空间里转动一根骨头，子骨头跟着转。 */
	static void Turn(FPoseContext& Output, const TCHAR* BoneName, const FQuat& Rotation)
	{
		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const int32 PoseIndex = Bones.GetPoseBoneIndexForBoneName(BoneName);
		const FCompactPoseBoneIndex Bone = PoseIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(PoseIndex));
		if (!Bone.IsValid())
		{
			return;
		}
		FQuat Parent = FQuat::Identity;
		for (FCompactPoseBoneIndex Up = Output.Pose.GetParentBoneIndex(Bone); Up.IsValid(); Up = Output.Pose.GetParentBoneIndex(Up))
		{
			Parent = Output.Pose[Up].GetRotation() * Parent;
		}
		Output.Pose[Bone].SetRotation((Parent.Inverse() * Rotation * Parent * Output.Pose[Bone].GetRotation()).GetNormalized());
	}

	static void Mix(FPoseContext& Output, const FIVAnimLayer& Layer, float UpperWeight, float LegWeight)
	{
		if (!Layer.Sequence || FMath::Max(UpperWeight, LegWeight) <= UE_KINDA_SMALL_NUMBER)
		{
			return;
		}
		FPoseContext Pose(Output);
		FAnimationPoseData PoseData(Pose);
		Layer.Sequence->GetAnimationPose(PoseData, FAnimExtractContext(static_cast<double>(Layer.Time), false, {}, Layer.bLoop));

		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Waist = Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetPoseBoneIndexForBoneName(TEXT("spine_01"))));
		TArray<bool, TInlineAllocator<128>> Upper;
		Upper.SetNumZeroed(Output.Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Output.Pose.GetParentBoneIndex(Bone);
			Upper[Bone.GetInt()] = Bone == Waist || (Parent.IsValid() && Upper[Parent.GetInt()]);
			const float Weight = Upper[Bone.GetInt()] ? UpperWeight : LegWeight;
			if (Weight > UE_KINDA_SMALL_NUMBER)
			{
				FTransform Result;
				Result.Blend(Output.Pose[Bone], Pose.Pose[Bone], Weight);
				Output.Pose[Bone] = Result;
			}
		}
	}
};

FAnimInstanceProxy* UIVAnimInstance::CreateAnimInstanceProxy()
{
	return new FIVAnimProxy(this);
}

UAnimSequence* UIVAnimInstance::Find(FName Name)
{
	if (const TObjectPtr<UAnimSequence>* Known = Loaded.Find(Name))
	{
		return *Known;
	}
	UAnimSequence* Sequence = LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/IVI/Anims/A_%s.A_%s"), *Name.ToString(), *Name.ToString()));
	Loaded.Add(Name, Sequence);
	return Sequence;
}

void UIVAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Base.Reset();
	BaseName = NAME_None;
	// 换职业模型时会重新初始化；先读好，对局中就不会卡顿
	if (Cast<AIVTeacherCharacter>(TryGetPawnOwner()))
	{
		for (const TCHAR* Name : { TEXT("Teacher_Idle"), TEXT("Teacher_Walk"), TEXT("Teacher_Run"), TEXT("Attack"), TEXT("Charge"), TEXT("RollCall"), TEXT("NoRunning"), TEXT("Grab"), TEXT("Carry"), TEXT("Stunned"), TEXT("Push"), TEXT("Kick"), TEXT("Place"), TEXT("ClimbOver"), TEXT("Teacher_Wipe"), TEXT("Teacher_Look"), TEXT("Teacher_Intro"), TEXT("Teacher_Finisher") })
		{
			Find(Name);
		}
	}
	else if (Cast<AIVStudentCharacter>(TryGetPawnOwner()))
	{
		for (const TCHAR* Name : { TEXT("Idle"), TEXT("Walk"), TEXT("Sneak"), TEXT("SneakWalk"), TEXT("Hack"), TEXT("Help"), TEXT("Keypad"), TEXT("Push"), TEXT("ClimbOver"), TEXT("PushOver"), TEXT("Hit"), TEXT("Down"), TEXT("Crawl"), TEXT("Carried"), TEXT("Detained"), TEXT("Hurt_Idle"), TEXT("Hurt_Run"), TEXT("Hurt_Walk"), TEXT("Fall"), TEXT("GetUp"), TEXT("Freed"), TEXT("Cheer"), TEXT("Look"), TEXT("Intro"), TEXT("Finisher"), TEXT("Collapse") })
		{
			Find(Name);
		}
	}
}

float UIVAnimInstance::GetSceneTime(const AIVCharacterBase& Character) const
{
	const FString Name = BaseName.ToString();
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	if (Name == TEXT("Collapse"))
	{
		return CastChecked<AIVStudentCharacter>(&Character)->GetCollapseTime();
	}
	return !Match ? -1.f : Name.EndsWith(TEXT("Intro")) ? Match->GetIntroTime() : Name.EndsWith(TEXT("Finisher")) ? Match->GetFinisherTime() : -1.f;
}

FName UIVAnimInstance::ChooseBase(const AIVCharacterBase& Character, float Speed) const
{
	const bool bMoving = Speed > MovingSpeed;
	if (Character.IsInFinisher())
	{
		return Character.IsA<AIVTeacherCharacter>() ? TEXT("Teacher_Finisher") : TEXT("Finisher");
	}
	if (const AIVStudentCharacter* Fallen = Cast<AIVStudentCharacter>(&Character); Fallen && Fallen->GetCollapseTime() >= 0.f)
	{
		return TEXT("Collapse");
	}
	if (!bMoving && Character.IsInIntro())
	{
		return Character.IsA<AIVTeacherCharacter>() ? TEXT("Teacher_Intro") : TEXT("Intro");
	}
	const UIVInteractableComponent* Target = Character.GetInteraction()->GetActiveTarget();
	const AActor* Object = Target ? Target->GetOwner() : nullptr;

	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		if (Teacher->IsDizzy() || Teacher->HasSpeedReason(EIVSpeedReason::Stagger))
		{
			return TEXT("Stunned");
		}
		if (Object && !Teacher->GetCarriedStudent())
		{
			return Object->IsA<AIVBookCart>() ? TEXT("Kick") : TEXT("Push");
		}
		if (Teacher->IsGloating())
		{
			return TEXT("Teacher_Wipe");
		}
		return !bMoving ? TEXT("Teacher_Idle") : Speed > RunSpeed ? TEXT("Teacher_Run") : TEXT("Teacher_Walk");
	}

	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Character);
	if (!Student)
	{
		return TEXT("Idle");
	}
	switch (Student->GetStatus()->GetState())
	{
	case EIVStudentState::Downed:
		return bMoving ? TEXT("Crawl") : TEXT("Down");
	case EIVStudentState::Carried:
		return TEXT("Carried");
	case EIVStudentState::Detained:
		return TEXT("Detained");
	default:
		break;
	}
	if (Object)
	{
		if (Object->IsA<AIVComputerTerminal>())
		{
			return TEXT("Hack");
		}
		if (Object->IsA<AIVExitDoor>())
		{
			return TEXT("Keypad");
		}
		return Object->IsA<AIVStudentCharacter>() || Object->IsA<AIVDetentionChair>() ? TEXT("Help") : TEXT("Push");
	}
	if (Student->bIsCrouched)
	{
		return bMoving ? TEXT("SneakWalk") : TEXT("Sneak");
	}
	if (Student->GetStatus()->GetState() == EIVStudentState::Warned)
	{
		return !bMoving ? TEXT("Hurt_Idle") : Speed > RunSpeed ? TEXT("Hurt_Run") : TEXT("Hurt_Walk");
	}
	return !bMoving ? FName(TEXT("Idle")) : Speed > RunSpeed ? Student->GetMoveName(TEXT("Run")) : FName(TEXT("Walk"));
}

void UIVAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	const AIVCharacterBase* Character = Cast<AIVCharacterBase>(TryGetPawnOwner());
	if (!Character)
	{
		return;
	}
	const float Speed = static_cast<float>(Character->GetVelocity().Size2D());
	const FName Wanted = ChooseBase(*Character, Speed);
	if (Wanted != BaseName)
	{
		if (UAnimSequence* Sequence = Find(Wanted))
		{
			// 走和跑之间切换时，保持同一只脚在前面
			const bool bSameStep = Base.Num() && IsGait(Wanted.ToString()) && IsGait(Base.Last().Sequence->GetName());
			const float Phase = bSameStep ? Base.Last().Time / Base.Last().Sequence->GetPlayLength() : 0.f;
			FIVAnimLayer& Layer = Base.AddDefaulted_GetRef();
			Layer.Sequence = Sequence;
			Layer.Weight = Base.Num() == 1 ? 1.f : 0.f;
			// 同一画面里的几个人不要整齐划一
			Layer.Time = BaseName.IsNone() ? FMath::Frac(GetUniqueID() * 0.37f) * Sequence->GetPlayLength() : Phase * Sequence->GetPlayLength();
		}
		BaseName = Wanted;
		if (Base.Num() && GetSceneTime(*Character) >= 0.f)
		{
			Base.Last().bLoop = false;	// 播完停在最后的姿势
		}
		static const bool bTesting = FParse::Param(FCommandLine::Get(), TEXT("IVSmoke"));
		UE_CLOG(bTesting, LogIV, Display, TEXT("MOVE %s %s%s"), *Character->GetName(), *Wanted.ToString(), Find(Wanted) ? TEXT("") : TEXT(" MISSING"));
	}
	const float Scale = static_cast<float>(GetSkelMeshComponent()->GetComponentScale().Z);
	for (FIVAnimLayer& Layer : Base)
	{
		Advance(Layer, DeltaSeconds * GetPlayRate(Layer.Sequence->GetName(), Speed, Scale));
		Layer.Weight = FMath::Min(1.f, Layer.Weight + DeltaSeconds / BaseBlendSeconds);
	}
	if (const float SceneTime = GetSceneTime(*Character); SceneTime >= 0.f && Base.Num())
	{
		Base.Last().Time = FMath::Min(SceneTime, Base.Last().Sequence->GetPlayLength());	// 和镜头对准
	}
	const int32 Top = Base.FindLastByPredicate([](const FIVAnimLayer& Layer) { return Layer.Weight >= 1.f; });
	if (Top > 0)
	{
		Base.RemoveAt(0, Top);
	}
	Still = FMath::FInterpTo(Still, 1.f - FMath::Clamp(Speed / 120.f, 0.f, 1.f), DeltaSeconds, 12.f);

	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(Character);
	const bool bCarrying = Teacher && Teacher->GetCarriedStudent();
	const bool bCharging = Teacher && Teacher->IsCharging();
	if (bCarrying || bCharging)
	{
		Carry.Sequence = Find(bCarrying ? TEXT("Carry") : TEXT("Charge"));
	}
	Carry.Weight = FMath::Clamp(Carry.Weight + (bCarrying || bCharging ? 1.f : -1.f) * DeltaSeconds / 0.25f, 0.f, 1.f);
	Advance(Carry, DeltaSeconds);

	UpdateLean(*Character, Speed, DeltaSeconds);
	UpdateExtras(*Character, Speed, DeltaSeconds);
	if (Action.Sequence)
	{
		Advance(Action, FreezeLeft > 0.f ? 0.f : DeltaSeconds * ActionRate);
		FreezeLeft = FMath::Max(0.f, FreezeLeft - DeltaSeconds);
		const bool bEnding = bActionStopping || Action.Time > Action.Sequence->GetPlayLength() - ActionOutSeconds * ActionRate;
		Action.Weight = FMath::Clamp(Action.Weight + (bEnding ? -DeltaSeconds / ActionOutSeconds : DeltaSeconds / ActionInSeconds), 0.f, 1.f);
		if (bEnding && Action.Weight <= 0.f)
		{
			Action = FIVAnimLayer();
		}
	}

	FIVAnimProxy& Proxy = GetProxyOnGameThread<FIVAnimProxy>();
	Proxy.Base = Base;
	Proxy.Carry = Carry;
	Proxy.Action = Action;
	Proxy.ActionLegWeight = bActionFullBody ? 1.f : Still;
	Proxy.Lean = Lean;
	Proxy.Look = Look;
}

void UIVAnimInstance::UpdateLean(const AIVCharacterBase& Character, float Speed, float DeltaSeconds)
{
	const float Yaw = static_cast<float>(Character.GetActorRotation().Yaw);
	const float Seconds = FMath::Max(DeltaSeconds, 0.001f);
	const float TurnRate = FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / Seconds;
	const float Acceleration = (Speed - LastSpeed) / Seconds;
	LastYaw = Yaw;
	LastSpeed = Speed;

	FVector2f WantedLean = FVector2f::ZeroVector;
	FVector2f WantedLook = FVector2f::ZeroVector;
	const FString Name = BaseName.ToString();
	const bool bUpright = Name.EndsWith(TEXT("Idle")) || Name == TEXT("Sneak") || (IsGait(Name) && Name != TEXT("Crawl"));
	if (bUpright)
	{
		WantedLean.X = FMath::Clamp(Acceleration * -0.006f, -7.f, 7.f);
		WantedLean.Y = FMath::Clamp(TurnRate * Speed * 0.00006f, -9.f, 9.f);
		const FRotator Aim = Character.GetBaseAimRotation();
		const float Side = FMath::FindDeltaAngleDegrees(Yaw, static_cast<float>(Aim.Yaw));
		if (FMath::Abs(Side) < 120.f)	// 镜头在正面时不要扭断脖子
		{
			WantedLook = FVector2f(FMath::Clamp(static_cast<float>(FRotator::NormalizeAxis(Aim.Pitch)) * 0.5f, -14.f, 18.f), FMath::Clamp(Side, -45.f, 45.f));
		}
	}
	Lean = FVector2f(FMath::Vector2DInterpTo(FVector2D(Lean), FVector2D(WantedLean), DeltaSeconds, 9.f));
	Look = FVector2f(FMath::Vector2DInterpTo(FVector2D(Look), FVector2D(WantedLook), DeltaSeconds, 7.f));
}

void UIVAnimInstance::UpdateExtras(const AIVCharacterBase& Character, float Speed, float DeltaSeconds)
{
	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character);
	const bool bCarrying = Teacher && Teacher->GetCarriedStudent();
	if (bWasCarrying && !bCarrying && !Teacher->IsDizzy() && !Teacher->HasSpeedReason(EIVSpeedReason::Stagger))
	{
		PlayAction(TEXT("Place"));
	}
	bWasCarrying = bCarrying;

	// 电脑破解完成：站着的人小小庆祝一下。“离开”和“完成”可能不在同一帧到达
	const UIVInteractableComponent* Target = Character.GetInteraction()->GetActiveTarget();
	if (const AIVComputerTerminal* Terminal = Target ? Cast<AIVComputerTerminal>(Target->GetOwner()) : nullptr)
	{
		LastTerminal = Terminal;
		SinceHack = 0.f;
	}
	else if (LastTerminal.IsValid())
	{
		SinceHack += DeltaSeconds;
		const bool bDone = LastTerminal->IsCompleted();
		if (bDone && !Teacher && Speed < MovingSpeed && !Action.Sequence)
		{
			PlayAction(TEXT("Cheer"));
		}
		if (bDone || SinceHack > 0.5f)
		{
			LastTerminal.Reset();
		}
	}

	const bool bIdle = BaseName == TEXT("Idle") || BaseName == TEXT("Teacher_Idle");
	if (!bIdle && bLookingAround)
	{
		StopAction();
		bLookingAround = false;
	}
	IdleSeconds = bIdle && !Action.Sequence ? IdleSeconds + DeltaSeconds : 0.f;
	if (IdleSeconds > NextLookAround)
	{
		PlayAction(Teacher ? TEXT("Teacher_Look") : TEXT("Look"));
		bLookingAround = true;
		NextLookAround = FMath::FRandRange(6.f, 12.f);
	}
}

void UIVAnimInstance::PlayAction(FName Name, bool bFullBody, float Seconds)
{
	if (UAnimSequence* Sequence = Find(Name))
	{
		UE_LOG(LogIV, Verbose, TEXT("ACTION %s"), *Name.ToString());
		Action.Sequence = Sequence;
		Action.Time = 0.f;	// 保留权重：连续两个动作之间不会跳一下
		Action.bLoop = false;
		ActionRate = Seconds > 0.f ? Sequence->GetPlayLength() / Seconds : 1.f;
		bActionFullBody = bFullBody;
		bActionStopping = false;
		bLookingAround = false;
		FreezeLeft = 0.f;
	}
}

void UIVAnimInstance::StopAction()
{
	bActionStopping = true;
}
