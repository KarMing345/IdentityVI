#include "UI/IVMainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UI/IVUIKit.h"

void UIVMainMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;

	UBorder* Root = Tree.ConstructWidget<UBorder>();
	Root->SetBrushColor(IVUI::Background);
	Root->SetHorizontalAlignment(HAlign_Left);	// 右边留给 3D 场景
	Root->SetPadding(FMargin(90.f, 0.f, 0.f, 0.f));
	Root->SetVerticalAlignment(VAlign_Center);
	Tree.RootWidget = Root;

	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(800.f);
	Root->AddChild(Size);
	UVerticalBox* Page = Tree.ConstructWidget<UVerticalBox>();
	UBorder* Sheet = IVUI::MakePanel(Tree, IVUI::Sheet, 24.f);	// 整页放在一张纸上，文字不受背景影响
	Size->AddChild(Sheet);
	Sheet->AddChild(Page);

	IVUI::AddText(Tree, *Page, TEXT("IDENTITY VI"), 44, IVUI::Accent, 0.f);
	IVUI::AddText(Tree, *Page, TEXT("Hack five computers. Find the password. Avoid the discipline teacher."), 15, IVUI::Muted, 24.f);

	UHorizontalBox* Columns = Tree.ConstructWidget<UHorizontalBox>();
	Page->AddChild(Columns);

	UBorder* LeftPanel = IVUI::MakePanel(Tree, IVUI::Panel, 22.f);
	Columns->AddChild(LeftPanel);
	IVUI::SetSpacing(*LeftPanel, FMargin(0.f, 0.f, 16.f, 0.f), true);
	UVerticalBox* Left = Tree.ConstructWidget<UVerticalBox>();
	LeftPanel->AddChild(Left);
	IVUI::AddText(Tree, *Left, TEXT("Your name"), 13, IVUI::Muted, 4.f);
	NameInput = IVUI::AddInput(Tree, *Left, TEXT("Player"), 18.f);
	NameInput->OnTextCommitted.AddDynamic(this, &UIVMainMenuWidget::HandleNameCommitted);
	HostButton = IVUI::AddButton(Tree, *Left, TEXT("Host a room"), IVUI::Good, [this]
	{
		GetSessions().SetPlayerName(NameInput->GetText().ToString());
		SetBusy(true, TEXT("Creating room..."));
		GetSessions().HostGame();
	}, 26.f);
	IVUI::AddText(Tree, *Left, TEXT("Join with the host's IP address"), 13, IVUI::Muted, 4.f);
	AddressInput = IVUI::AddInput(Tree, *Left, TEXT("192.168.1.23"));
	AddressButton = IVUI::AddButton(Tree, *Left, TEXT("Join by IP"), IVUI::Student, [this]
	{
		GetSessions().SetPlayerName(NameInput->GetText().ToString());
		SetBusy(true, TEXT("Connecting..."));
		GetSessions().JoinByAddress(AddressInput->GetText().ToString());
	}, 26.f);
	IVUI::AddButton(Tree, *Left, TEXT("Quit"), IVUI::Panel, [this]
	{
		UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
	}, 0.f);

	UBorder* RightPanel = IVUI::MakePanel(Tree, IVUI::Panel, 22.f);
	Columns->AddChild(RightPanel);
	IVUI::SetSpacing(*RightPanel, FMargin(0.f), true);
	UVerticalBox* Right = Tree.ConstructWidget<UVerticalBox>();
	RightPanel->AddChild(Right);
	IVUI::AddText(Tree, *Right, TEXT("Rooms on this network"), 13, IVUI::Muted, 8.f);
	RoomList = Tree.ConstructWidget<UVerticalBox>();
	Right->AddChild(RoomList);
	IVUI::SetSpacing(*RoomList, FMargin(0.f, 0.f, 0.f, 12.f), true);
	RefreshButton = IVUI::AddButton(Tree, *Right, TEXT("Refresh"), IVUI::Student, [this] { Search(); }, 0.f);

	StatusText = IVUI::AddText(Tree, *Page, FString(), 15);
	IVUI::SetSpacing(*StatusText, FMargin(4.f, 18.f, 4.f, 8.f));
	CancelButton = IVUI::AddButton(Tree, *Page, TEXT("Cancel"), IVUI::Teacher, [this] { GetSessions().LeaveGame(); });
}

void UIVMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	NameInput->SetText(FText::FromString(GetSessions().GetPlayerName()));
	GetSessions().OnSessionEvent.AddUniqueDynamic(this, &UIVMainMenuWidget::HandleSessionEvent);
	SetBusy(false, FString());
	const FString Reason = GetSessions().ConsumeDisconnectReason();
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

void UIVMainMenuWidget::Search()
{
	RoomList->ClearChildren();
	IVUI::AddText(*WidgetTree, *RoomList, TEXT("Searching..."), 15, IVUI::Muted);
	RefreshButton->SetIsEnabled(false);
	GetSessions().FindGames();
}

void UIVMainMenuWidget::RebuildRoomList()
{
	RoomList->ClearChildren();
	const TArray<FString> Names = GetSessions().GetFoundGameNames();
	if (Names.IsEmpty())
	{
		IVUI::AddText(*WidgetTree, *RoomList, TEXT("No rooms found. If a friend is hosting, try their IP address instead."), 15, IVUI::Muted);
	}
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		IVUI::AddButton(*WidgetTree, *RoomList, Names[Index] + TEXT("'s room"), IVUI::Student, [this, Index]
		{
			GetSessions().SetPlayerName(NameInput->GetText().ToString());
			SetBusy(true, TEXT("Joining..."));
			GetSessions().JoinFoundGame(Index);
		});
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
		SetStatus(Detail == TEXT("InvalidAddress") ? FString(TEXT("Enter an address like 192.168.1.23")) : TEXT("Could not join (") + Detail + TEXT(")."), true);
		break;
	case EIVSessionEvent::Disconnected:
		SetBusy(false, FString());
		SetStatus(Detail, true);
		break;
	}
}

void UIVMainMenuWidget::SetBusy(bool bBusy, const FString& Status)
{
	for (UWidget* Widget : TArray<UWidget*>{ HostButton, RefreshButton, AddressButton, NameInput, AddressInput, RoomList })
	{
		Widget->SetIsEnabled(!bBusy);
	}
	CancelButton->SetVisibility(bBusy ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	SetStatus(Status, false);
}

void UIVMainMenuWidget::SetStatus(const FString& Status, bool bProblem)
{
	StatusText->SetText(FText::FromString(Status));
	StatusText->SetColorAndOpacity(FSlateColor(bProblem ? IVUI::Accent : IVUI::Ink));
}
