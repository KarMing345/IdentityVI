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
#include "Core/IVTypes.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"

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
		{ TEXT("SneakWalk"), 72.f, 1.7f },
		{ TEXT("Teacher_Run"), 267.f, 1.3f },
		{ TEXT("Run"), 278.f, 1.25f },
		{ TEXT("Walk"), 59.f, 2.2f },
		{ TEXT("Crawl"), 24.f, 1.9f },
	};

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
		return true;
	}

private:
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
		for (const TCHAR* Name : { TEXT("Teacher_Idle"), TEXT("Teacher_Walk"), TEXT("Teacher_Run"), TEXT("Attack"), TEXT("RollCall"), TEXT("NoRunning"), TEXT("Grab"), TEXT("Carry"), TEXT("Stunned"), TEXT("Push") })
		{
			Find(Name);
		}
	}
	else if (Cast<AIVStudentCharacter>(TryGetPawnOwner()))
	{
		for (const TCHAR* Name : { TEXT("Idle"), TEXT("Walk"), TEXT("Sneak"), TEXT("SneakWalk"), TEXT("Hack"), TEXT("Help"), TEXT("Keypad"), TEXT("Push"), TEXT("Vault"), TEXT("Hit"), TEXT("Down"), TEXT("Crawl"), TEXT("Carried"), TEXT("Detained") })
		{
			Find(Name);
		}
	}
}

FName UIVAnimInstance::ChooseBase(const AIVCharacterBase& Character, float Speed) const
{
	const bool bMoving = Speed > MovingSpeed;
	const UIVInteractableComponent* Target = Character.GetInteraction()->GetActiveTarget();
	const AActor* Object = Target ? Target->GetOwner() : nullptr;

	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		if (Teacher->IsDizzy())
		{
			return TEXT("Stunned");
		}
		if (Object && !Teacher->GetCarriedStudent())
		{
			return TEXT("Push");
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
			FIVAnimLayer& Layer = Base.AddDefaulted_GetRef();
			Layer.Sequence = Sequence;
			Layer.Weight = Base.Num() == 1 ? 1.f : 0.f;
			// 同一画面里的几个人不要整齐划一
			Layer.Time = BaseName.IsNone() ? FMath::Frac(GetUniqueID() * 0.37f) * Sequence->GetPlayLength() : 0.f;
		}
		BaseName = Wanted;
		static const bool bTesting = FParse::Param(FCommandLine::Get(), TEXT("IVSmoke"));
		UE_CLOG(bTesting, LogIV, Display, TEXT("MOVE %s %s%s"), *Character->GetName(), *Wanted.ToString(), Find(Wanted) ? TEXT("") : TEXT(" MISSING"));
	}
	const float Scale = static_cast<float>(GetSkelMeshComponent()->GetComponentScale().Z);
	for (FIVAnimLayer& Layer : Base)
	{
		Advance(Layer, DeltaSeconds * GetPlayRate(Layer.Sequence->GetName(), Speed, Scale));
		Layer.Weight = FMath::Min(1.f, Layer.Weight + DeltaSeconds / BaseBlendSeconds);
	}
	const int32 Top = Base.FindLastByPredicate([](const FIVAnimLayer& Layer) { return Layer.Weight >= 1.f; });
	if (Top > 0)
	{
		Base.RemoveAt(0, Top);
	}
	Still = FMath::FInterpTo(Still, 1.f - FMath::Clamp(Speed / 120.f, 0.f, 1.f), DeltaSeconds, 12.f);

	const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(Character);
	const bool bCarrying = Teacher && Teacher->GetCarriedStudent();
	if (bCarrying && !Carry.Sequence)
	{
		Carry.Sequence = Find(TEXT("Carry"));
	}
	Carry.Weight = FMath::Clamp(Carry.Weight + (bCarrying ? 1.f : -1.f) * DeltaSeconds / 0.25f, 0.f, 1.f);
	Advance(Carry, DeltaSeconds);

	if (Action.Sequence)
	{
		Advance(Action, DeltaSeconds);
		const bool bEnding = bActionStopping || Action.Time > Action.Sequence->GetPlayLength() - ActionOutSeconds;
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
}

void UIVAnimInstance::PlayAction(FName Name, bool bFullBody)
{
	if (UAnimSequence* Sequence = Find(Name))
	{
		UE_LOG(LogIV, Verbose, TEXT("ACTION %s"), *Name.ToString());
		Action.Sequence = Sequence;
		Action.Time = 0.f;	// 保留权重：连续两个动作之间不会跳一下
		Action.bLoop = false;
		bActionFullBody = bFullBody;
		bActionStopping = false;
	}
}

void UIVAnimInstance::StopAction()
{
	bActionStopping = true;
}
