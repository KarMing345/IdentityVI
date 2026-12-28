#include "Dev/IVScreenshotTour.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UI/IVUIKit.h"
#include "Components/TextBlock.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogIVTour, Log, All);

bool UIVScreenshotTour::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("IVPhotos")) && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UIVScreenshotTour::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	FString List;
	FParse::Value(FCommandLine::Get(), TEXT("IVTour="), Folder);
	FParse::Value(FCommandLine::Get(), TEXT("IVViews="), List, false);
	List.ParseIntoArray(Views, TEXT(";"));
}

void UIVScreenshotTour::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player || Views.IsEmpty())
	{
		return;
	}
	if (Index >= Views.Num())
	{
		FPlatformMisc::RequestExit(false);
		return;
	}
	TArray<FString> Parts;
	Views[Index].ParseIntoArray(Parts, TEXT(","));
	const bool bOwnCamera = Parts.Num() >= 6;	// 只给名称 = 用场景本来的画面
	if (bOwnCamera)
	{
		if (!Camera)
		{
			ACameraActor* Actor = GetWorld()->SpawnActor<ACameraActor>();
			Actor->GetCameraComponent()->SetFieldOfView(90.f);
			Actor->GetCameraComponent()->SetConstraintAspectRatio(false);
			Camera = Actor;
		}
		Camera->SetActorLocationAndRotation(FVector(FCString::Atod(*Parts[1]), FCString::Atod(*Parts[2]), FCString::Atod(*Parts[3])),
			FRotator(FCString::Atod(*Parts[4]), FCString::Atod(*Parts[5]), 0.0));
		if (Parts.Num() >= 7)	// 第七个数是视角宽度：从正上方拍平面图，先拿掉天花板、雾，还有本来会被天花板挡住的月光
		{
			Cast<ACameraActor>(Camera)->GetCameraComponent()->SetFieldOfView(FCString::Atof(*Parts[6]));
			for (AActor* Actor : TActorRange<AActor>(GetWorld()))
			{
				// 最初的 L_Library 没有 Roof 标记，看模型名称
				const UStaticMeshComponent* Model = Actor->FindComponentByClass<UStaticMeshComponent>();
				const FString MeshName = GetNameSafe(Model ? Model->GetStaticMesh() : nullptr);
				if (Actor->ActorHasTag(TEXT("Roof")) || MeshName.StartsWith(TEXT("SM_Ceiling")) || MeshName == TEXT("SM_LightPanel") || Actor->IsA<AExponentialHeightFog>())
				{
					Actor->SetActorHiddenInGame(true);
				}
				if (UExponentialHeightFogComponent* Fog = Actor->FindComponentByClass<UExponentialHeightFogComponent>())
				{
					Fog->SetVisibility(false);
				}
				if (UDirectionalLightComponent* Moon = Actor->FindComponentByClass<UDirectionalLightComponent>())
				{
					Moon->SetVisibility(false);
				}
			}
		}
		Player->SetViewTarget(Camera);
		if (APawn* Pawn = Player->GetPawn())
		{
			Pawn->SetActorHiddenInGame(true);	// 不让默认的球形玩家入镜
		}
	}

	if (Elapsed == 0.f && Parts.Num() == 2)	// "名称,按钮文字"：先按下那个按钮再拍
	{
		for (TObjectIterator<UIVButton> Button; Button; ++Button)
		{
			if (Button->GetWorld() == GetWorld() && Button->Label && Button->Label->GetText().ToString() == Parts[1])
			{
				Button->OnClicked.Broadcast();
				break;
			}
		}
	}
	Elapsed += DeltaTime;
	// 第一张多等一会儿，让着色器和贴图加载完；之后等雾和抗锯齿稳定
	const float Settle = Index == 0 ? 8.f : 2.f;
	if (!bShot && Elapsed > Settle)
	{
		FScreenshotRequest::RequestScreenshot(Folder / Parts[0] + TEXT(".png"), true, false);
		UE_LOG(LogIVTour, Display, TEXT("TOUR %s  frame %.1f ms"), *Parts[0], DeltaTime * 1000.f);
		bShot = true;
	}
	else if (bShot && Elapsed > Settle + 0.6f)
	{
		bShot = false;
		Elapsed = 0.f;
		++Index;
	}
}