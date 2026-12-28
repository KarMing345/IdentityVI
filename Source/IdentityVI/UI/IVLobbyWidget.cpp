#include "UI/IVLobbyWidget.h"
#include "Dev/IVEditorPlay.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Core/IVFeedback.h"
#include "Core/IVLobbyGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Online/IVRoomCode.h"
#include "Online/IVSessionSubsystem.h"
#include "TimerManager.h"
#include "UI/IVUIKit.h"

void UIVLobbyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Page = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Page;

	// 只压暗底部，角色站在卡片上方
	USizeBox* ShadeSize = Tree.ConstructWidget<USizeBox>();
	ShadeSize->SetHeightOverride(560.f);
	ShadeSize->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* ShadeSlot = Page->AddChildToOverlay(ShadeSize);
	ShadeSlot->SetHorizontalAlignment(HAlign_Fill);
	ShadeSlot->SetVerticalAlignment(VAlign_Bottom);
	UImage* Shade = Tree.ConstructWidget<UImage>();
	Shade->SetBrushFromTexture(IVUI::Picture(TEXT("FadeUp")));
	Shade->SetColorAndOpacity(FLinearColor(0.004f, 0.010f, 0.034f, 0.92f));
	ShadeSize->AddChild(Shade);

	Header = Tree.ConstructWidget<UHorizontalBox>();
	UOverlaySlot* HeaderSlot = Page->AddChildToOverlay(Header);
	HeaderSlot->SetHorizontalAlignment(HAlign_Fill);
	HeaderSlot->SetVerticalAlignment(VAlign_Top);
	HeaderSlot->SetPadding(FMargin(36.f, 28.f));

	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1480.f);
	UOverlaySlot* MainSlot = Page->AddChildToOverlay(Size);
	MainSlot->SetHorizontalAlignment(HAlign_Center);
	MainSlot->SetVerticalAlignment(VAlign_Bottom);
	MainSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 30.f));
	UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
	Size->AddChild(Column);
	Cards = IVUI::AddRow(Tree, *Column, 16.f);
	Actions = IVUI::AddRow(Tree, *Column, 0.f);

	const bool bHost = GetWorld()->GetNetMode() != NM_Client;
	BuildHeader(bHost);
	BuildCards();
	BuildActions(bHost);
	if (bHost)
	{
		BuildMapPicker(*Page);	// 最后加，盖在其他东西上面
	}
	Refresh();
	// 不用 NativeTick：窗口被挡住或最小化时它会停，按钮状态就不更新了
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &UIVLobbyWidget::Refresh, 0.2f, true);
}

void UIVLobbyWidget::BuildHeader(bool bHost)
{
	UWidgetTree& Tree = *WidgetTree;
	const auto Chip = [&](const TCHAR* Icon, const FLinearColor& Color) -> UHorizontalBox*
	{
		UBorder* Panel = IVUI::MakePanel(Tree, IVUI::Glass, FMargin(18.f, 9.f), 22.f);
		Header->AddChild(Panel);
		IVUI::SetSpacing(*Panel, FMargin(0.f, 0.f, 12.f, 0.f), false, VAlign_Center);
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		Panel->AddChild(Row);
		UImage* Image = IVUI::AddImage(Tree, *Row, Icon, FVector2D(22.f), Color);
		IVUI::SetSpacing(*Image, FMargin(0.f, 0.f, 12.f, 0.f), false, VAlign_Center);
		return Row;
	};
	IVUI::AddText(Tree, *Chip(TEXT("IconMoon"), IVUI::Lamp), TEXT("LOBBY"), 20, IVUI::TextColor, 0.f, true);
	PlayersText = IVUI::AddText(Tree, *Chip(TEXT("IconUsers"), IVUI::Muted), FString(), 14, IVUI::TextColor, 0.f);
	// 每个人都看得到这一局用哪张地图
	UHorizontalBox* MapRow = Chip(TEXT("IconMap"), IVUI::Lamp);
	MapText = IVUI::AddText(Tree, *MapRow, FString(), 14, IVUI::TextColor, 0.f, true);
	IVUI::SetSpacing(*MapText, FMargin(0.f), false, VAlign_Center);
	if (!bHost)
	{
		return;
	}
	const UIVSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UIVSessionSubsystem>();
	const auto CodeChip = [&](const TCHAR* Title, const FString& Code, int32 FontSize)
	{
		UHorizontalBox* Row = Chip(TEXT("IconDoor"), IVUI::Mint);
		IVUI::AddText(Tree, *Row, Title, 14, IVUI::Muted, 0.f);
		const FString Shown = IVRoomCode::Format(Code);
		UTextBlock* CodeText = IVUI::AddText(Tree, *Row, Shown, FontSize, IVUI::Lamp, 0.f, true);
		IVUI::SetSpacing(*CodeText, FMargin(10.f, 0.f, 14.f, 0.f), false, VAlign_Center);
		IVUI::AddButton(Tree, *Row, FString(), IVUI::Raised, [Shown] { FPlatformApplicationMisc::ClipboardCopy(*Shown); }, 0.f, TEXT("IconCopy"), 11);
	};
	if (IVEditorPlay::PlayerCount(GetWorld()))
	{
		IVUI::AddText(Tree, *Chip(TEXT("IconNetwork"), IVUI::Sky), TEXT("Editor multiplayer"), 14, IVUI::TextColor, 0.f);
		return;
	}
	const FString Code = Sessions->GetRoomCode();
	if (Code.IsEmpty())
	{
		IVUI::AddText(Tree, *Chip(TEXT("IconNetwork"), IVUI::Coral), TEXT("No network found, so others cannot join"), 14, IVUI::TextColor, 0.f);
		return;
	}
	CodeChip(Sessions->IsOnlineRoom() ? TEXT("ROOM CODE") : TEXT("ROOM CODE (same Wi-Fi)"), Code, 24);
	if (const FString VpnCode = Sessions->GetVpnRoomCode(); !VpnCode.IsEmpty())
	{
		CodeChip(TEXT("For friends on your VPN"), VpnCode, 14);
	}
}

void UIVLobbyWidget::BuildCards()
{
	UWidgetTree& Tree = *WidgetTree;
	for (const IVUI::FRoleLook& Look : IVUI::GetRoles())
	{
		FSlotView& View = Slots.AddDefaulted_GetRef();
		View.Team = Look.Team;
		View.StudentRole = Look.StudentRole;
		View.Color = Look.Color;
		UBorder* Card = IVUI::MakePanel(Tree, IVUI::Glass, FMargin(20.f, 16.f), 20.f);
		View.Card = Card;
		Cards->AddChild(Card);
		IVUI::SetSpacing(*Card, FMargin(Slots.Num() == 1 ? 0.f : 7.f, 0.f, Slots.Num() == 4 ? 0.f : 7.f, 0.f), true);
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Card->AddChild(Box);

		UHorizontalBox* Title = IVUI::AddRow(Tree, *Box, 10.f);
		UBorder* Stripe = IVUI::MakePanel(Tree, Look.Color, FMargin(4.f, 13.f), 4.f, FLinearColor::Transparent);
		Title->AddChild(Stripe);
		IVUI::SetSpacing(*Stripe, FMargin(0.f, 0.f, 12.f, 0.f), false, VAlign_Center);
		IVUI::AddText(Tree, *Title, FString(Look.Name).ToUpper(), 19, IVUI::TextColor, 0.f, true);

		const auto Line = [&](const TCHAR* Key, const TCHAR* Icon, const TCHAR* Text)
		{
			UHorizontalBox* Row = IVUI::AddRow(Tree, *Box, 7.f);
			if (Key)
			{
				IVUI::AddKey(Tree, *Row, Key);
			}
			else
			{
				UImage* Image = IVUI::AddImage(Tree, *Row, Icon, FVector2D(18.f), IVUI::Lamp);
				IVUI::SetSpacing(*Image, FMargin(5.f, 0.f, 13.f, 0.f), false, VAlign_Center);
			}
			IVUI::AddText(Tree, *Row, Text, 12, IVUI::TextColor, 0.f);
		};
		Line(nullptr, TEXT("IconStar"), Look.Trait);
		Line(TEXT("Q"), nullptr, Look.AbilityQ);
		if (*Look.AbilityF)
		{
			Line(TEXT("F"), nullptr, Look.AbilityF);
		}

		UHorizontalBox* Person = IVUI::AddRow(Tree, *Box, 0.f);
		IVUI::SetSpacing(*Person, FMargin(0.f, 6.f, 0.f, 12.f), true, VAlign_Bottom);	// 填满，让四张卡片的按钮对齐
		UImage* StateIcon = IVUI::AddImage(Tree, *Person, TEXT("IconUser"), FVector2D(20.f), IVUI::Muted);
		IVUI::SetSpacing(*StateIcon, FMargin(4.f, 0.f, 12.f, 0.f), false, VAlign_Center);
		View.StateIcon = StateIcon;
		View.Occupant = IVUI::AddText(Tree, *Person, TEXT("-"), 15, IVUI::TextColor, 0.f, true);
		View.Button = IVUI::AddButton(Tree, *Box, TEXT("Choose"), Look.Color, [this, Team = Look.Team, StudentRole = Look.StudentRole]
		{
			const AIVPlayerState* Own = GetOwnState();
			const bool bMine = Own && Own->GetTeam() == Team && Own->GetStudentRole() == StudentRole;
			if (AIVPlayerController* Player = GetPlayer())
			{
				Player->ServerChooseTeam(bMine ? EIVTeam::None : Team, bMine ? EIVStudentRole::None : StudentRole);
			}
		}, 0.f);
	}
}

void UIVLobbyWidget::BuildActions(bool bHost)
{
	UWidgetTree& Tree = *WidgetTree;
	const FMargin Gap(0.f, 0.f, 10.f, 0.f);
	UIVButton* Leave = IVUI::AddButton(Tree, *Actions, bHost ? TEXT("Close room") : TEXT("Leave"), IVUI::Raised, [this]
	{
		GetGameInstance()->GetSubsystem<UIVSessionSubsystem>()->LeaveGame();
	}, 0.f, TEXT("IconLeave"));
	IVUI::SetSpacing(*Leave, Gap);
	if (bHost)
	{
		CountButton = IVUI::AddButton(Tree, *Actions, TEXT("Match size"), IVUI::Raised, [this]
		{
			if (const AIVLobbyGameState* Lobby = GetLobby())
			{
				const int32 Count = Lobby->GetRequiredPlayers();
				GetPlayer()->ServerSetRequiredPlayers(Count <= AIVLobbyGameState::MinTestPlayers ? AIVLobbyGameState::MaxPlayers : Count - 1);
			}
		}, 0.f, TEXT("IconUsers"));
		IVUI::SetSpacing(*CountButton, Gap);
		MapButton = IVUI::AddButton(Tree, *Actions, TEXT("Change map"), IVUI::Raised, [this] { MapPicker->SetVisibility(ESlateVisibility::Visible); }, 0.f, TEXT("IconMap"));
		IVUI::SetSpacing(*MapButton, Gap);
	}
	StatusText = IVUI::AddText(Tree, *Actions, FString(), 15, IVUI::TextColor, 0.f);
	StatusText->SetJustification(ETextJustify::Right);
	StatusText->SetAutoWrapText(true);
	IVUI::SetSpacing(*StatusText, FMargin(10.f, 0.f, 20.f, 0.f), true, VAlign_Center);
	ReadyButton = IVUI::AddButton(Tree, *Actions, TEXT("Ready"), IVUI::Mint, [this]
	{
		if (const AIVPlayerState* Own = GetOwnState())
		{
			GetPlayer()->ServerSetReady(!Own->IsReady());
		}
	}, 0.f, TEXT("IconCheck"), 17);
	IVUI::SetSpacing(*ReadyButton, FMargin(0.f));
	if (bHost)
	{
		StartButton = IVUI::AddButton(Tree, *Actions, TEXT("Start match"), IVUI::Lamp, [this] { GetPlayer()->ServerStartMatch(); }, 0.f, TEXT("IconPlay"), 17);
		IVUI::SetSpacing(*StartButton, FMargin(10.f, 0.f, 0.f, 0.f));
	}
}

void UIVLobbyWidget::BuildMapPicker(UOverlay& Page)
{
	UWidgetTree& Tree = *WidgetTree;
	MapPicker = IVUI::AddModal(Tree, Page, TEXT("Choose the map"), 1500.f, [&](UVerticalBox& Box)
	{
		UHorizontalBox* Row = IVUI::AddRow(Tree, Box, 0.f);
		for (int32 Index = 0; Index < IVMaps::Num; ++Index)
		{
			const IVMaps::FMapInfo& Map = IVMaps::All[Index];
			FMapView& View = MapViews.AddDefaulted_GetRef();
			UBorder* Card = IVUI::MakePanel(Tree, IVUI::Raised, FMargin(16.f), 18.f);
			View.Card = Card;
			Row->AddChild(Card);
			IVUI::SetSpacing(*Card, FMargin(Index ? 8.f : 0.f, 0.f, Index < IVMaps::Num - 1 ? 8.f : 0.f, 0.f), true);
			UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
			Card->AddChild(Column);
			UImage* Photo = IVUI::AddImage(Tree, *Column, Map.Picture, FVector2D(312.f, 195.f));
			IVUI::SetSpacing(*Photo, FMargin(0.f, 0.f, 0.f, 12.f));
			IVUI::AddText(Tree, *Column, Map.Name, 18, IVUI::TextColor, 6.f, true);
			UTextBlock* Detail = IVUI::AddText(Tree, *Column, Map.Detail, 12, IVUI::Muted, 14.f);
			Detail->SetAutoWrapText(true);
			IVUI::SetSpacing(*Detail, FMargin(0.f, 0.f, 0.f, 14.f), true);
			View.Button = IVUI::AddButton(Tree, *Column, TEXT("Play here"), IVUI::Lamp, [this, Index]
			{
				GetPlayer()->ServerSetMap(Index);
				MapPicker->SetVisibility(ESlateVisibility::Collapsed);
			}, 0.f);
		}
	});
}

void UIVLobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	constexpr float IntroSeconds = 1.2f;
	if (ShownSeconds > IntroSeconds)
	{
		return;
	}
	ShownSeconds += FMath::Min(InDeltaTime, 0.05f);
	IVUI::SetReveal(*Header, ShownSeconds, 0.1f, FVector2D(0.0, -40.0));
	IVUI::SetReveal(*Actions, ShownSeconds, 0.5f, FVector2D(0.0, 40.0));
	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		IVUI::SetReveal(*Slots[Index].Card, ShownSeconds, 0.15f + Index * 0.08f, FVector2D(0.0, 60.0));
	}
}

void UIVLobbyWidget::Refresh()
{
	const AIVLobbyGameState* Lobby = GetLobby();
	const AIVPlayerState* Own = GetOwnState();
	if (!Lobby || !Own)
	{
		return;
	}

	int32 NumReady = 0;
	for (FSlotView& View : Slots)
	{
		const AIVPlayerState* Occupant = Lobby->FindOccupant(View.Team, View.StudentRole);
		const bool bMine = Occupant == Own;
		const bool bReady = Occupant && Occupant->IsReady();
		NumReady += bReady ? 1 : 0;
		View.Occupant->SetText(FText::FromString(Occupant ? Occupant->GetPlayerName() + (bMine ? TEXT(" (you)") : TEXT("")) : FString(TEXT("Open"))));
		const int32 State = (!Occupant ? 0 : bMine ? 2 : 1) + (bReady ? 3 : 0);
		if (State != View.ShownState)
		{
			View.ShownState = State;
			const FLinearColor Edge = bReady ? IVUI::Mint : bMine ? View.Color : IVUI::LineColor;
			View.Card->SetBrush(FSlateRoundedBoxBrush(bMine ? FMath::Lerp(IVUI::Glass, FLinearColor(View.Color.R, View.Color.G, View.Color.B, 0.92f), 0.10f) : IVUI::Glass, 20.f, Edge, bMine || bReady ? 3.f : 2.f));
			View.StateIcon->SetBrushFromTexture(IVUI::Picture(bReady ? TEXT("IconCheck") : TEXT("IconUser")));
			View.StateIcon->SetColorAndOpacity(bReady ? IVUI::Mint : Occupant ? IVUI::TextColor : IVUI::Muted);
			View.Occupant->SetColorAndOpacity(FSlateColor(Occupant ? IVUI::TextColor : IVUI::Muted));
			View.Button->SetLook(bMine || Occupant ? IVUI::Raised : View.Color);
		}
		View.Button->SetLabel(bMine ? TEXT("Give up role") : Occupant ? TEXT("Taken") : TEXT("Choose"));
		View.Button->SetIsEnabled(bMine || !Occupant);
	}
	if (NumReady > SeenReady)
	{
		IVFeedback::Play2D(this, TEXT("Ready"), 0.7f);
	}
	SeenReady = NumReady;

	PlayersText->SetText(FText::FromString(FString::JoinBy(Lobby->PlayerArray, TEXT(",  "),
		[](const APlayerState* Player) { return Player ? Player->GetPlayerName() : FString(); })));
	if (Lobby->GetMapIndex() != ShownMap)
	{
		ShownMap = Lobby->GetMapIndex();
		MapText->SetText(FText::FromString(IVMaps::All[ShownMap].Name));
		for (int32 Index = 0; Index < MapViews.Num(); ++Index)
		{
			const bool bChosen = Index == ShownMap;
			MapViews[Index].Card->SetBrush(FSlateRoundedBoxBrush(IVUI::Raised, 18.f, bChosen ? IVUI::Mint : IVUI::LineColor, bChosen ? 4.f : 2.f));
			MapViews[Index].Button->SetLabel(bChosen ? TEXT("Selected") : TEXT("Play here"));
			MapViews[Index].Button->SetLook(bChosen ? IVUI::Mint : IVUI::Lamp);
		}
	}
	const FString Blocker = Lobby->GetStartBlocker();
	StatusText->SetText(FText::FromString(!Blocker.IsEmpty() ? Blocker : StartButton ? FString(TEXT("Everyone is ready. You can start!")) : FString(TEXT("Everyone is ready. Waiting for the host to start."))));
	StatusText->SetColorAndOpacity(FSlateColor(Blocker.IsEmpty() ? IVUI::Lamp : IVUI::TextColor));
	ReadyButton->SetLabel(Own->IsReady() ? TEXT("Not ready") : TEXT("Ready"));
	ReadyButton->SetLook(Own->IsReady() ? IVUI::Raised : IVUI::Mint);
	ReadyButton->SetIsEnabled(Own->GetTeam() != EIVTeam::None);
	if (StartButton)
	{
		StartButton->SetIsEnabled(Blocker.IsEmpty());
		const int32 Count = Lobby->GetRequiredPlayers();
		CountButton->SetLabel(FString::Printf(TEXT("Match size: %d%s"), Count, Count < AIVLobbyGameState::MaxPlayers ? TEXT(" (test)") : TEXT("")));
	}
}

AIVPlayerController* UIVLobbyWidget::GetPlayer() const
{
	return GetOwningPlayer<AIVPlayerController>();
}

AIVPlayerState* UIVLobbyWidget::GetOwnState() const
{
	return GetOwningPlayerState<AIVPlayerState>();
}

AIVLobbyGameState* UIVLobbyWidget::GetLobby() const
{
	return GetWorld() ? GetWorld()->GetGameState<AIVLobbyGameState>() : nullptr;
}
