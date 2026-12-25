#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "Online/IVSessionSubsystem.h"
#include "IVMainMenuWidget.generated.h"

class UBorder;
class UEditableTextBox;
class UIVButton;
class UTextBlock;
class UVerticalBox;

/** 主菜单：名字、建房、搜索局域网房间、输入房间号加入、玩法说明、设置。 */
UCLASS()
class UIVMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION() void HandleSessionEvent(EIVSessionEvent Event, const FString& Detail);
	UFUNCTION() void HandleNameCommitted(const FText& Text, ETextCommit::Type Method);
	UFUNCTION() void HandleCodeCommitted(const FText& Text, ETextCommit::Type Method);
	void JoinByCode();
	UIVSessionSubsystem& GetSessions() const;
	void Search();
	/** 建房或连接期间锁住其他按钮，只留"取消"。 */
	void SetBusy(bool bBusy, const FString& Status);
	void SetStatus(const FString& Status, bool bProblem);
	void RebuildRoomList();
	/** 房间列表里的一行提示。 */
	void ShowRoomNote(const TCHAR* Icon, const FString& Text);

	UPROPERTY() TObjectPtr<UEditableTextBox> NameInput;
	UPROPERTY() TObjectPtr<UEditableTextBox> CodeInput;
	UPROPERTY() TObjectPtr<UVerticalBox> RoomList;
	UPROPERTY() TObjectPtr<UBorder> StatusBar;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText;
	UPROPERTY() TObjectPtr<UIVButton> HostButton;
	UPROPERTY() TObjectPtr<UIVButton> RefreshButton;
	UPROPERTY() TObjectPtr<UIVButton> JoinButton;
	UPROPERTY() TObjectPtr<UIVButton> CancelButton;
	/** 依次滑入的部分。 */
	UPROPERTY() TArray<TObjectPtr<UWidget>> Sections;
	float ShownSeconds = 0.f;
};
