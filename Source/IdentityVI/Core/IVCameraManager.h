#pragma once

#include "Camera/PlayerCameraManager.h"
#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "IVCameraManager.generated.h"

struct FIVFinisher;

/**
 * 平时完全跟着引擎的镜头。两种时候接管：
 *   斩杀：所有人看同一组镜头；
 *   在椅子上被淘汰：只有本人看自己晕倒。
 * 每台电脑按服务器的时钟自己算，不用同步镜头。
 */
UCLASS()
class IDENTITYVI_API AIVCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

protected:
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

private:
	struct FShot
	{
		FVector From;
		FVector Look;
		float Fov = 60.f;
	};

	/** 两个角色连线上的坐标：X = 从学生往老师，Y = 学生的左边，Z = 离地高度。 */
	static FShot GetFinisherShot(float Time);
	static FShot GetCollapseShot(float Time);
	/** 放进画面：镜头不穿墙，切镜头时不留残影。 */
	void Apply(FTViewTarget& OutVT, const FShot& Shot, float Shake, int32 ShotIndex);

	/** 站在镜头和主角之间的人，这一格先不画。 */
	void HideBystanders(const FVector& From, const FVector& Look, const AActor& Star);
	void ShowBystanders();

	TArray<TWeakObjectPtr<AActor>> Hidden;
	int32 LastShot = -1;
};
