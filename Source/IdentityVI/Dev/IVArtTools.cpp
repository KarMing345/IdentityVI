#include "Dev/IVArtTools.h"

#include "Animation/Skeleton.h"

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