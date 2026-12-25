#include "Dev/IVArtTools.h"

#include "Animation/Skeleton.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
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
