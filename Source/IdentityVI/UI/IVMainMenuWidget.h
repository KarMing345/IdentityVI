#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Online/IVSessionSubsystem.h"
#include "IVMainMenuWidget.generated.h"

class UEditableTextBox;
class UIVButton;
class UTextBlock;
class UVerticalBox;

/** 主菜单：名字、建房、搜索局域网房间、用 IP 加入。 */
UCLASS()
class UIVMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	UFUNCTION() void HandleSessionEvent(EIVSessionEvent Event, const FString& Detail);
	UFUNCTION() void HandleNameCommitted(const FText& Text, ETextCommit::Type Method);
	UIVSessionSubsystem& GetSessions() const;
	void Search();
	/** 建房或连接期间锁住其他按钮，只留"取消"。 */
	void SetBusy(bool bBusy, const FString& Status);
	void SetStatus(const FString& Status, bool bProblem);
	void RebuildRoomList();

	UPROPERTY() TObjectPtr<UEditableTextBox> NameInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> AddressInput;
	UPROPERTY() TObjectPtr<UVerticalBox> RoomList;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UIVButton> HostButton;
	UPROPERTY() TObjectPtr<UIVButton> RefreshButton;
	UPROPERTY() TObjectPtr<UIVButton> AddressButton;
	UPROPERTY() TObjectPtr<UIVButton> CancelButton;
};
