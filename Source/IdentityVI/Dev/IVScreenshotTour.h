#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IVScreenshotTour.generated.h"

/** 开发工具：用 -IVTour=<文件夹> -IVViews=<名称,x,y,z,pitch,yaw;...> 启动时，依次在每个机位截图然后退出。用法见 Tools/TakePhotos.ps1。 */
UCLASS()
class UIVScreenshotTour : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UIVScreenshotTour, STATGROUP_Tickables); }

private:
	FString Folder;
	TArray<FString> Views;
	int32 Index = 0;
	float Elapsed = 0.f;
	bool bShot = false;
	UPROPERTY() TObjectPtr<AActor> Camera;
};