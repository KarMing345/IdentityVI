#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "IVArtTools.generated.h"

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

	/** 建立运行时字体资源 /Game/IVI/UI/F_UI，内含 Regular 与 Bold 两种字重。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Art")
	static UFont* MakeFont(const FString& PackageName, const FString& RegularFile, const FString& BoldFile);
};