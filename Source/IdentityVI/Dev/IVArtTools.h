#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IVArtTools.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeleton;
class UFont;

/** 只给 Tools/Art 的导入脚本用，游戏本身不调用。 */
UCLASS()
class UIVArtTools : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 让动画只提供旋转，骨骼长度改用模型自己的，这样 Q 版的短手短脚不会被动画拉长。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Art")
	static bool KeepMeshProportions(USkeleton* Skeleton);

	/**
	 * 建立一个动作。Rotations = 每帧每根骨骼相对站立姿势的旋转（x y z w，组件空间）；Pelvis = 每帧骨盆位置（Mesh 的尺寸）。
	 * 没有列出的骨骼跟着上一级走。
	 */
	UFUNCTION(BlueprintCallable, Category = "IV|Art")
	static UAnimSequence* MakeAnim(const FString& PackageName, USkeletalMesh* Mesh, const TArray<FName>& Bones, const TArray<float>& Rotations, const TArray<float>& Pelvis, int32 Frames, int32 Fps);

	/** 建立运行时字体资源 /Game/IVI/UI/F_UI，内含 Regular 与 Bold 两种字重。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Art")
	static UFont* MakeFont(const FString& PackageName, const FString& RegularFile, const FString& BoldFile);
};