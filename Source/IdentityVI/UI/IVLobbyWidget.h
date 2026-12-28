#pragma once

#include "Blueprint/UserWidget.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVLobbyWidget.generated.h"

class AIVLobbyGameState;
class AIVPlayerController;
class AIVPlayerState;
class UBorder;
class UHorizontalBox;
class UImage;
class UIVButton;
class UOverlay;
class UTextBlock;
class UWidget;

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
		FLinearColor Color;
		TWeakObjectPtr<UBorder> Card;
		TWeakObjectPtr<UImage> StateIcon;
		TWeakObjectPtr<UTextBlock> Occupant;
		TWeakObjectPtr<UIVButton> Button;
		/** 0 空位，1 有人，2 自己，+3 已准备；改变时才重画边框。 */
		int32 ShownState = -1;
	};

	void BuildHeader(bool bHost);
	void BuildCards();
	void BuildActions(bool bHost);
	/** 房主的选图窗口：四张从正上方拍的场景。 */
	void BuildMapPicker(UOverlay& Page);
	void Refresh();
	AIVPlayerController* GetPlayer() const;
	AIVPlayerState* GetOwnState() const;
	AIVLobbyGameState* GetLobby() const;

	struct FMapView
	{
		TWeakObjectPtr<UBorder> Card;
		TWeakObjectPtr<UIVButton> Button;
	};

	TArray<FSlotView> Slots;
	TArray<FMapView> MapViews;
	int32 ShownMap = INDEX_NONE;
	FTimerHandle RefreshTimer;
	int32 SeenReady = 0;
	float ShownSeconds = 0.f;
	UPROPERTY() TObjectPtr<UHorizontalBox> Header;
	UPROPERTY() TObjectPtr<UHorizontalBox> Cards;
	UPROPERTY() TObjectPtr<UHorizontalBox> Actions;
	UPROPERTY() TObjectPtr<UTextBlock> PlayersText;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UIVButton> ReadyButton;
	UPROPERTY() TObjectPtr<UIVButton> StartButton;
	UPROPERTY() TObjectPtr<UIVButton> CountButton;
	UPROPERTY() TObjectPtr<UIVButton> MapButton;
	UPROPERTY() TObjectPtr<UWidget> MapPicker;
	UPROPERTY() TObjectPtr<UTextBlock> MapText;
};
