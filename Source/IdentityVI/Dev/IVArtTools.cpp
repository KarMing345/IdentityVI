#include "Dev/IVArtTools.h"

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

bool UIVArtTools::KeepMeshProportions(USkeleton* Skeleton)
{
#if WITH_EDITOR
	if (!Skeleton)
	{
		return false;
	}
	Skeleton->Modify();
	const FReferenceSkeleton& Bones = Skeleton->GetReferenceSkeleton();
	for (int32 Index = 0; Index < Bones.GetRawBoneNum(); ++Index)
	{
		const FName Name = Bones.GetBoneName(Index);
		EBoneTranslationRetargetingMode::Type Mode = EBoneTranslationRetargetingMode::Skeleton;
		if (Name == TEXT("root") || Name == TEXT("interaction") || Name == TEXT("center_of_mass"))
		{
			Mode = EBoneTranslationRetargetingMode::Animation;
		}
		else if (Name == TEXT("pelvis") || Name.ToString().StartsWith(TEXT("ik_")))
		{
			// 身体起伏和脚的目标点要按身高等比缩小
			Mode = EBoneTranslationRetargetingMode::AnimationScaled;
		}
		Skeleton->SetBoneTranslationRetargetingMode(Index, Mode);
	}
	Skeleton->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

UFont* UIVArtTools::MakeFont(const FString& PackageName, const FString& RegularFile, const FString& BoldFile)
{
#if WITH_EDITOR
	TArray<uint8> Data[2];
	if (!FFileHelper::LoadFileToArray(Data[0], *RegularFile) || !FFileHelper::LoadFileToArray(Data[1], *BoldFile))
	{
		return nullptr;
	}
	UPackage* Package = CreatePackage(*PackageName);
	UFont* Font = NewObject<UFont>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
	Font->FontCacheType = EFontCacheType::Runtime;
	Font->LegacyFontSize = 16;
	Font->LegacyFontName = TEXT("Regular");
	TArray<FTypefaceEntry>& Fonts = Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
	Fonts.Reset();
	const FString Files[] = { RegularFile, BoldFile };
	const TCHAR* Names[] = { TEXT("Regular"), TEXT("Bold") };
	for (int32 Index = 0; Index < 2; ++Index)
	{
		// 不走普通的字体导入：它需要 Slate，在无界面的命令行里会崩溃。数据直接存在 F_UI 里
		UFontFace* Face = NewObject<UFontFace>(Font, Names[Index], RF_Public);
		Face->InitializeFromBulkData(Files[Index], EFontHinting::Default, Data[Index].GetData(), Data[Index].Num());
		Face->LoadingPolicy = EFontLoadingPolicy::Inline;
		Fonts.Add_GetRef(FTypefaceEntry(Names[Index])).Font = FFontData(Face);
	}
	Package->MarkPackageDirty();
	return Font;
#else
	return nullptr;
#endif
}

UAnimSequence* UIVArtTools::MakeAnim(const FString& PackageName, USkeletalMesh* Mesh, const TArray<FName>& Bones, const TArray<float>& Rotations, const TArray<float>& Pelvis, int32 Frames, int32 Fps)
{
#if WITH_EDITOR
	const int32 NumKeys = Frames + 1;
	if (!Mesh || !Mesh->GetSkeleton() || Rotations.Num() != NumKeys * Bones.Num() * 4 || Pelvis.Num() != NumKeys * 3)
	{
		return nullptr;
	}
	const FReferenceSkeleton& Reference = Mesh->GetRefSkeleton();
	const TArray<FTransform>& LocalPose = Reference.GetRefBonePose();
	const int32 NumBones = Reference.GetNum();
	TArray<FTransform> World;
	TArray<int32> Track;
	for (int32 Bone = 0; Bone < NumBones; ++Bone)
	{
		const int32 Parent = Reference.GetParentIndex(Bone);
		World.Add(Parent == INDEX_NONE ? LocalPose[Bone] : LocalPose[Bone] * World[Parent]);
		Track.Add(Bones.IndexOfByKey(Reference.GetBoneName(Bone)));
	}
	const int32 PelvisBone = Reference.FindBoneIndex(TEXT("pelvis"));
	const FReferenceSkeleton& SkeletonBones = Mesh->GetSkeleton()->GetReferenceSkeleton();
	// 骨盆位移在播放时会按模型身高缩小（AnimationScaled），这里先放大回去
	const double PelvisScale = SkeletonBones.GetRefBonePose()[SkeletonBones.FindBoneIndex(TEXT("pelvis"))].GetTranslation().Size() / LocalPose[PelvisBone].GetTranslation().Size();

	TArray<TArray<FVector>> Positions;
	TArray<TArray<FQuat>> Turns;
	Positions.SetNum(Bones.Num());
	Turns.SetNum(Bones.Num());
	for (int32 Key = 0; Key < NumKeys; ++Key)
	{
		TArray<FQuat> Delta;
		for (int32 Bone = 0; Bone < NumBones; ++Bone)
		{
			const int32 Parent = Reference.GetParentIndex(Bone);
			const FQuat ParentDelta = Parent == INDEX_NONE ? FQuat::Identity : Delta[Parent];
			const int32 Index = Track[Bone];
			if (Index == INDEX_NONE)
			{
				Delta.Add(ParentDelta);
				continue;
			}
			const float* Q = &Rotations[(Key * Bones.Num() + Index) * 4];
			const FQuat& Turn = Delta.Add_GetRef(FQuat(Q[0], Q[1], Q[2], Q[3]).GetNormalized());
			const FQuat ParentWorld = Parent == INDEX_NONE ? FQuat::Identity : ParentDelta * World[Parent].GetRotation();
			FQuat Local = (ParentWorld.Inverse() * (Turn * World[Bone].GetRotation())).GetNormalized();
			if (Turns[Index].Num())
			{
				Local.EnforceShortestArcWith(Turns[Index].Last());
			}
			Turns[Index].Add(Local);
			FVector Position = LocalPose[Bone].GetTranslation();
			if (Bone == PelvisBone)
			{
				const float* P = &Pelvis[Key * 3];
				Position = World[Parent].InverseTransformPosition(FVector(P[0], P[1], P[2])) * PelvisScale;
			}
			Positions[Index].Add(Position);
		}
	}

	UPackage* Package = CreatePackage(*PackageName);
	UAnimSequence* Sequence = NewObject<UAnimSequence>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
	Sequence->SetSkeleton(Mesh->GetSkeleton());
	IAnimationDataController& Controller = Sequence->GetController();
	Controller.InitializeModel();
	Controller.OpenBracket(FText::FromString(TEXT("MakeAnim")), false);
	Controller.SetFrameRate(FFrameRate(Fps, 1), false);
	Controller.SetNumberOfFrames(Frames, false);
	for (int32 Index = 0; Index < Bones.Num(); ++Index)
	{
		TArray<FVector> Scales;
		Scales.Init(FVector::OneVector, NumKeys);
		if (Turns[Index].Num() != NumKeys || !Controller.AddBoneCurve(Bones[Index], false)
			|| !Controller.SetBoneTrackKeys(Bones[Index], Positions[Index], Turns[Index], Scales, false))
		{
			Controller.CloseBracket(false);
			return nullptr;
		}
	}
	Controller.NotifyPopulated();
	Controller.CloseBracket(false);
	Package->MarkPackageDirty();
	return Sequence;
#else
	return nullptr;
#endif
}
