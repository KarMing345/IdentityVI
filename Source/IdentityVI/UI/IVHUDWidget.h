#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "IVHUDWidget.generated.h"

class AIVGameState;
class AIVPlayerState;

/** WBP_HUD 的基类：提供已整理好的数据，外观全部在蓝图里做。 */
UCLASS(Abstract)
class IDENTITYVI_API UIVHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "IV") AIVGameState* GetMatchState() const;
	UFUNCTION(BlueprintPure, Category = "IV") AIVPlayerState* GetOwnState() const;

	/** 学生的密码栏，例如 "4 _ 7 _ _"；老师得到空字符串。 */
	UFUNCTION(BlueprintPure, Category = "IV") FText GetPasswordText() const;
	/** 剩余时间，例如 "09:41"。 */
	UFUNCTION(BlueprintPure, Category = "IV") FText GetRemainingTimeText() const;
};
