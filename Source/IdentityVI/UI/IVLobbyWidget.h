#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVLobbyWidget.generated.h"

class AIVLobbyGameState;
class AIVPlayerController;
class AIVPlayerState;
class UIVButton;
class UTextBlock;

/** 大厅：四个位置、准备、房主开始。每 0.2 秒按复制来的数据刷新，不自己保存状态。 */
UCLASS()
class UIVLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FSlotView
	{
		EIVTeam Team = EIVTeam::None;
		EIVStudentRole StudentRole = EIVStudentRole::None;
		TWeakObjectPtr<UTextBlock> Occupant;
		TWeakObjectPtr<UIVButton> Button;
	};

	void Refresh();
	AIVPlayerController* GetPlayer() const;
	AIVPlayerState* GetOwnState() const;
	AIVLobbyGameState* GetLobby() const;

	TArray<FSlotView> Slots;
	float RefreshCountdown = 0.f;
	UPROPERTY() TObjectPtr<UTextBlock> PlayersText;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UIVButton> ReadyButton;
	UPROPERTY() TObjectPtr<UIVButton> StartButton;
	UPROPERTY() TObjectPtr<UIVButton> CountButton;
};
