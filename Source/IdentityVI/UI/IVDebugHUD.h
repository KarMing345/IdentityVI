#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "IVDebugHUD.generated.h"

/** 灰盒阶段的临时 HUD，只用文字。正式 WBP_HUD 做好后在 GameMode 里换掉。 */
UCLASS()
class IDENTITYVI_API AIVDebugHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawLine(const FString& Text, const FLinearColor& Color = FLinearColor::White);
	void DrawMarker(const FVector& Location, const FString& Label, const FLinearColor& Color);
	void DrawTeacherMarkers();
	void DrawInteraction();

	float LineY = 0.f;
};
