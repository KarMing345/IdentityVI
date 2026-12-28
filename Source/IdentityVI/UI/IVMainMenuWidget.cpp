#include "UI/IVMainMenuWidget.h"
#include "Dev/IVEditorPlay.h"
#include "Engine/World.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/IVUIKit.h"

namespace
{
	FString DescribeJoinFailure(const FString& Detail)
	{
		if (Detail == TEXT("InvalidCode"))
		{
			return TEXT("That room code is not right. Check it with the host.");
		}
		if (Detail == TEXT("NoSuchRoom"))
		{
			return TEXT("No room with that code. It may have closed.");
		}
		if (Detail == TEXT("OnlineFailed"))
		{
			return TEXT("Could not reach the online service. Check your internet connection.");
		}
		if (Detail == TEXT("OnlineOff"))
		{
			return TEXT("This copy of the game cannot join online rooms. Get the latest version from the host.");
		}
		return TEXT("Could not join (") + Detail + TEXT(").");
	}
}

void UIVMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Page = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Page;

	// 左边压暗，文字清楚，右边完整留给角色和场景
	USizeBox* ShadeSize = Tree.ConstructWidget<USizeBox>();
	ShadeSize->SetWidthOverride(1150.f);
	ShadeSize->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* ShadeSlot = Page->AddChildToOverlay(ShadeSize);
	ShadeSlot->SetHorizontalAlignment(HAlign_Left);
	ShadeSlot->SetVerticalAlignment(VAlign_Fill);
	UImage* Shade = Tree.ConstructWidget<UImage>();
	Shade->SetBrushFromTexture(IVUI::Picture(TEXT("FadeRight")));
	Shade->SetColorAndOpacity(FLinearColor(0.004f, 0.010f, 0.034f, 0.93f));
	ShadeSize->AddChild(Shade);

	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(640.f);
	UOverlaySlot* MainSlot = Page->AddChildToOverlay(Size);
	MainSlot->SetHorizontalAlignment(HAlign_Left);
	MainSlot->SetVerticalAlignment(VAlign_Center);
	MainSlot->SetPadding(FMargin(76.f, 0.f, 0.f, 0.f));
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
	Size->AddChild(Column);

	Sections.Add(IVUI::AddImage(Tree, *Column, TEXT("Logo"), FVector2D(620.f, 232.5f)));
	Sections.Add(IVUI::AddText(Tree, *Column, TEXT("The library is closed. Four computers, one password, and a teacher who never misses a sound."), 15, IVUI::TextColor, 24.f));

	UHorizontalBox* Player = IVUI::AddRow(Tree, *Column, 14.f);
	Sections.Add(Player);
	UImage* NameIcon = IVUI::AddImage(Tree, *Player, TEXT("IconUser"), FVector2D(22.f), IVUI::Lamp);
	IVUI::SetSpacing(*NameIcon, FMargin(6.f, 0.f, 14.f, 0.f), false, VAlign_Center);
	NameInput = IVUI::AddInput(Tree, *Player, TEXT("Player"));
	IVUI::SetSpacing(*NameInput, FMargin(0.f), true, VAlign_Center);
	NameInput->OnTextCommitted.AddDynamic(this, &UIVMainMenuWidget::HandleNameCommitted);

	HostButton = IVUI::AddButton(Tree, *Column, TEXT("Host a room"), IVUI::Lamp, [this]
	{
		GetSessions().SetPlayerName(NameInput->GetText().ToString());
		SetBusy(true, TEXT("Creating room..."));
		GetSessions().HostGame();
	}, 14.f, TEXT("IconPlay"), 20);
	Sections.Add(HostButton);

	UHorizontalBox* Code = IVUI::AddRow(Tree, *Column, 14.f);
	Sections.Add(Code);
	UImage* CodeIcon = IVUI::AddImage(Tree, *Code, TEXT("IconDoor"), FVector2D(24.f), IVUI::Sky);
	IVUI::SetSpacing(*CodeIcon, FMargin(5.f, 0.f, 13.f, 0.f), false, VAlign_Center);
	CodeInput = IVUI::AddInput(Tree, *Code, TEXT("Room code"));
	CodeInput->WidgetStyle.SetFont(IVUI::TextFont(20, true));
	IVUI::SetSpacing(*CodeInput, FMargin(0.f, 0.f, 10.f, 0.f), true, VAlign_Center);
	CodeInput->OnTextCommitted.AddDynamic(this, &UIVMainMenuWidget::HandleCodeCommitted);
	JoinButton = IVUI::AddButton(Tree, *Code, TEXT("Join"), IVUI::Sky, [this] { JoinByCode(); }, 0.f, nullptr, 20);

	UBorder* Rooms = IVUI::MakePanel(Tree, IVUI::Glass, FMargin(20.f, 16.f));
	Column->AddChild(Rooms);
	IVUI::SetSpacing(*Rooms, FMargin(0.f, 0.f, 0.f, 14.f));
	Sections.Add(Rooms);
	// 联机房间只靠房间号，不会出现在附近的列表里
	Rooms->SetVisibility(GetSessions().IsOnlineAvailable() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	UVerticalBox* RoomBox = Tree.ConstructWidget<UVerticalBox>();
	Rooms->AddChild(RoomBox);
	UHorizontalBox* RoomHeader = IVUI::AddRow(Tree, *RoomBox, 10.f);
	UTextBlock* RoomTitle = IVUI::AddText(Tree, *RoomHeader, TEXT("Open rooms nearby"), 15, IVUI::TextColor, 0.f, true);
	IVUI::SetSpacing(*RoomTitle, FMargin(0.f), true, VAlign_Center);
	RefreshButton = IVUI::AddButton(Tree, *RoomHeader, TEXT("Refresh"), IVUI::Raised, [this] { Search(); }, 0.f, TEXT("IconRefresh"), 12);
	USizeBox* ListSize = Tree.ConstructWidget<USizeBox>();
	ListSize->SetMinDesiredHeight(104.f);
	RoomBox->AddChild(ListSize);
	RoomList = Tree.ConstructWidget<UVerticalBox>();
	ListSize->AddChild(RoomList);

	// 弹窗要最后加，才会盖在最上面；按钮点下去时才读指针
	UHorizontalBox* Footer = IVUI::AddRow(Tree, *Column, 0.f);
	Sections.Add(Footer);
	UWidget* Guide = nullptr;
	UWidget* Options = nullptr;
	UOverlay* Popups = Tree.ConstructWidget<UOverlay>();
	Popups->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	Guide = IVUI::AddModal(Tree, *Popups, TEXT("How to play"), 1120.f, [&Tree](UVerticalBox& Box) { IVUI::FillGuide(Tree, Box); });
	Options = IVUI::AddModal(Tree, *Popups, TEXT("Settings"), 620.f, [&Tree](UVerticalBox& Box) { IVUI::FillSettings(Tree, Box); });
	const auto Open = [](UWidget* Popup) { return [Popup] { Popup->SetVisibility(ESlateVisibility::Visible); }; };
	const FMargin Gap(0.f, 0.f, 10.f, 0.f);
	IVUI::SetSpacing(*IVUI::AddButton(Tree, *Footer, TEXT("How to play"), IVUI::Raised, Open(Guide), 0.f, TEXT("IconBook"), 13), Gap);
	IVUI::SetSpacing(*IVUI::AddButton(Tree, *Footer, TEXT("Settings"), IVUI::Raised, Open(Options), 0.f, TEXT("IconSettings"), 13), Gap);
	IVUI::AddButton(Tree, *Footer, TEXT("Quit"), IVUI::Raised, [this]
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}, 0.f, TEXT("IconLeave"), 13);

	// 状态条固定在下方中间，出现时不会把菜单顶来顶去
	StatusBar = IVUI::MakePanel(Tree, IVUI::Glass, FMargin(22.f, 10.f), 24.f, IVUI::Lamp);
	UOverlaySlot* StatusSlot = Page->AddChildToOverlay(StatusBar);
	StatusSlot->SetHorizontalAlignment(HAlign_Center);
	StatusSlot->SetVerticalAlignment(VAlign_Bottom);
	StatusSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 34.f));
	UHorizontalBox* StatusRow = Tree.ConstructWidget<UHorizontalBox>();
	StatusBar->AddChild(StatusRow);
	StatusText = IVUI::AddText(Tree, *StatusRow, FString(), 15, IVUI::TextColor, 0.f);
	CancelButton = IVUI::AddButton(Tree, *StatusRow, TEXT("Cancel"), IVUI::Coral, [this] { GetSessions().LeaveGame(); }, 0.f, nullptr, 13);
	IVUI::SetSpacing(*CancelButton, FMargin(18.f, 0.f, 0.f, 0.f));

	UOverlaySlot* PopupSlot = Page->AddChildToOverlay(Popups);
	PopupSlot->SetHorizontalAlignment(HAlign_Fill);
	PopupSlot->SetVerticalAlignment(VAlign_Fill);
}

void UIVMainMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	constexpr float IntroSeconds = 1.5f;
	if (ShownSeconds > IntroSeconds)
	{
		return;
	}
	ShownSeconds += FMath::Min(InDeltaTime, 0.05f);	// 载入时的长帧不要把动画跳过
	for (int32 Index = 0; Index < Sections.Num(); ++Index)
	{
		IVUI::SetReveal(*Sections[Index], ShownSeconds, 0.10f + Index * 0.07f, FVector2D(-50.0, 0.0));
	}
}

void UIVMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	NameInput->SetText(FText::FromString(GetSessions().GetPlayerName()));
	GetSessions().OnSessionEvent.AddUniqueDynamic(this, &UIVMainMenuWidget::HandleSessionEvent);
	SetBusy(false, FString());
	const FString Reason = GetSessions().ConsumeDisconnectReason();
	if (IVEditorPlay::PlayerCount(GetWorld()))
	{
		const bool bHost = GetWorld()->GetNetMode() == NM_ListenServer;
		SetBusy(true, bHost ? TEXT("Editor multiplayer: click Host a room to bring all windows into the lobby.")
			: TEXT("Editor multiplayer: waiting for the host to open the lobby."));
		CancelButton->SetVisibility(ESlateVisibility::Collapsed);
		HostButton->SetIsEnabled(bHost);
		return;
	}
	Search();
	if (!Reason.IsEmpty())
	{
		SetStatus(Reason, true);
	}
}

void UIVMainMenuWidget::NativeDestruct()
{
	GetSessions().OnSessionEvent.RemoveDynamic(this, &UIVMainMenuWidget::HandleSessionEvent);
	Super::NativeDestruct();
}

UIVSessionSubsystem& UIVMainMenuWidget::GetSessions() const
{
	return *GetGameInstance()->GetSubsystem<UIVSessionSubsystem>();
}

void UIVMainMenuWidget::HandleNameCommitted(const FText& Text, ETextCommit::Type Method)
{
	GetSessions().SetPlayerName(Text.ToString());
	NameInput->SetText(FText::FromString(GetSessions().GetPlayerName()));
}

void UIVMainMenuWidget::HandleCodeCommitted(const FText& Text, ETextCommit::Type Method)
{
	if (Method == ETextCommit::OnEnter)
	{
		JoinByCode();
	}
}

void UIVMainMenuWidget::JoinByCode()
{
	GetSessions().SetPlayerName(NameInput->GetText().ToString());
	SetBusy(true, TEXT("Joining..."));
	GetSessions().JoinByCode(CodeInput->GetText().ToString());
}

void UIVMainMenuWidget::Search()
{
	ShowRoomNote(TEXT("IconSearch"), TEXT("Searching..."));
	RefreshButton->SetIsEnabled(false);
	GetSessions().FindGames();
}

void UIVMainMenuWidget::RebuildRoomList()
{
	const TArray<FString> Names = GetSessions().GetFoundGameNames();
	if (Names.IsEmpty())
	{
		ShowRoomNote(TEXT("IconMoon"), TEXT("None found. If a friend is hosting, type their room code above."));
		return;
	}
	RoomList->ClearChildren();
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		IVUI::AddButton(*WidgetTree, *RoomList, Names[Index] + TEXT("'s room"), IVUI::Sky, [this, Index]
		{
			GetSessions().SetPlayerName(NameInput->GetText().ToString());
			SetBusy(true, TEXT("Joining..."));
			GetSessions().JoinFoundGame(Index);
		}, 8.f, TEXT("IconDoor"));
	}
}

void UIVMainMenuWidget::HandleSessionEvent(EIVSessionEvent Event, const FString& Detail)
{
	switch (Event)
	{
	case EIVSessionEvent::SearchFinished:
		RefreshButton->SetIsEnabled(HostButton->GetIsEnabled());
		RebuildRoomList();
		RoomList->SetIsEnabled(HostButton->GetIsEnabled());
		break;
	case EIVSessionEvent::HostFailed:
		SetBusy(false, FString());
		SetStatus(TEXT("Could not create the room (") + Detail + TEXT(")."), true);
		break;
	case EIVSessionEvent::JoinFailed:
		SetBusy(false, FString());
		SetStatus(DescribeJoinFailure(Detail), true);
		break;
	case EIVSessionEvent::Disconnected:
		SetBusy(false, FString());
		SetStatus(Detail, true);
		break;
	}
}

void UIVMainMenuWidget::SetBusy(bool bBusy, const FString& Status)
{
	for (UWidget* Widget : TArray<UWidget*>{ HostButton, RefreshButton, JoinButton, NameInput, CodeInput, RoomList })
	{
		Widget->SetIsEnabled(!bBusy);
	}
	CancelButton->SetVisibility(bBusy ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	SetStatus(Status, false);
}

void UIVMainMenuWidget::SetStatus(const FString& Status, bool bProblem)
{
	StatusText->SetText(FText::FromString(Status));
	StatusText->SetColorAndOpacity(FSlateColor(IVUI::TextColor));
	StatusBar->SetBrush(FSlateRoundedBoxBrush(IVUI::Glass, 24.f, bProblem ? IVUI::Coral : IVUI::Lamp, 2.f));
	StatusBar->SetVisibility(Status.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
}

void UIVMainMenuWidget::ShowRoomNote(const TCHAR* Icon, const FString& Text)
{
	RoomList->ClearChildren();
	UHorizontalBox* Row = IVUI::AddRow(*WidgetTree, *RoomList);
	UImage* Image = IVUI::AddImage(*WidgetTree, *Row, Icon, FVector2D(26.f), IVUI::Muted);
	IVUI::SetSpacing(*Image, FMargin(2.f, 6.f, 14.f, 6.f), false, VAlign_Center);
	UTextBlock* Note = IVUI::AddText(*WidgetTree, *Row, Text, 13, IVUI::Muted, 0.f);
	Note->SetAutoWrapText(true);
	IVUI::SetSpacing(*Note, FMargin(0.f), true, VAlign_Center);
}
