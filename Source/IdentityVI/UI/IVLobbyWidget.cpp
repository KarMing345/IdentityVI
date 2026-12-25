#include "UI/IVLobbyWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Core/IVLobbyGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Online/IVSessionSubsystem.h"
#include "UI/IVUIKit.h"

namespace
{
	struct FSlotInfo
	{
		EIVTeam Team;
		EIVStudentRole StudentRole;
		const TCHAR* Title;
		const TCHAR* Description;
	};

	const FSlotInfo SlotInfos[] = {
		{ EIVTeam::Teacher, EIVStudentRole::None, TEXT("GURU DISIPLIN"), TEXT("Q: reveal moving students. F: slow the student you aim at.") },
		{ EIVTeam::Student, EIVStudentRole::Scholar, TEXT("SCHOLAR"), TEXT("Hacks 15% faster. Q: easier calibrations.") },
		{ EIVTeam::Student, EIVStudentRole::Athlete, TEXT("ATHLETE"), TEXT("Vaults 15% faster. Q: sprint for 3 seconds.") },
		{ EIVTeam::Student, EIVStudentRole::Monitor, TEXT("MONITOR"), TEXT("Heals and rescues 25% faster. Q: speed up a teammate.") },
	};
}

void UIVLobbyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;

	UBorder* Root = Tree.ConstructWidget<UBorder>();
	Root->SetBrushColor(IVUI::Background);
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Bottom);	// 四个角色站在卡片上方
	Root->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));
	Tree.RootWidget = Root;
	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(1290.f);
	Root->AddChild(Size);
	UVerticalBox* Page = Tree.ConstructWidget<UVerticalBox>();
	UBorder* Sheet = IVUI::MakePanel(Tree, IVUI::Sheet, 24.f);	// 整页放在一张纸上，文字不受背景影响
	Size->AddChild(Sheet);
	Sheet->AddChild(Page);

	const bool bHost = GetWorld()->GetNetMode() != NM_Client;
	IVUI::AddText(Tree, *Page, TEXT("LOBBY"), 34, IVUI::Accent, 2.f);
	FString Hint = TEXT("Pick a role, then press Ready.");
	if (bHost)
	{
		const TArray<FString> Addresses = GetGameInstance()->GetSubsystem<UIVSessionSubsystem>()->GetLocalAddresses();
		Hint = Addresses.IsEmpty() ? FString(TEXT("You are the host. No network connection was found, so others cannot join."))
			: TEXT("You are the host. Others can join with IP: ") + FString::Join(Addresses, TEXT("  or  "));
	}
	IVUI::AddText(Tree, *Page, Hint, 15, IVUI::Muted, 18.f);

	UHorizontalBox* Cards = Tree.ConstructWidget<UHorizontalBox>();
	Page->AddChild(Cards);
	IVUI::SetSpacing(*Cards, FMargin(0.f, 0.f, 0.f, 18.f));
	for (const FSlotInfo& Info : SlotInfos)
	{
		const FLinearColor Color = Info.Team == EIVTeam::Teacher ? IVUI::Teacher : IVUI::Student;
		UBorder* Card = IVUI::MakePanel(Tree, IVUI::Panel, 16.f);
		Cards->AddChild(Card);
		IVUI::SetSpacing(*Card, FMargin(0.f, 0.f, Slots.Num() < 3 ? 12.f : 0.f, 0.f), true);
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Card->AddChild(Box);
		IVUI::AddText(Tree, *Box, Info.Title, 18, IVUI::Ink, 4.f);
		UTextBlock* Description = IVUI::AddText(Tree, *Box, Info.Description, 13, IVUI::Muted);
		IVUI::SetSpacing(*Description, FMargin(0.f, 0.f, 0.f, 14.f), true);	// 填满，让四张卡片的按钮对齐

		FSlotView& View = Slots.AddDefaulted_GetRef();
		View.Team = Info.Team;
		View.StudentRole = Info.StudentRole;
		View.Occupant = IVUI::AddText(Tree, *Box, TEXT("-"), 16, IVUI::Ink, 12.f);
		View.Button = IVUI::AddButton(Tree, *Box, TEXT("Choose"), Color, [this, Team = Info.Team, StudentRole = Info.StudentRole]
		{
			const AIVPlayerState* Own = GetOwnState();
			const bool bMine = Own && Own->GetTeam() == Team && Own->GetStudentRole() == StudentRole;
			if (AIVPlayerController* Player = GetPlayer())
			{
				Player->ServerChooseTeam(bMine ? EIVTeam::None : Team, bMine ? EIVStudentRole::None : StudentRole);
			}
		}, 0.f);
	}

	PlayersText = IVUI::AddText(Tree, *Page, FString(), 15, IVUI::Muted, 6.f);
	StatusText = IVUI::AddText(Tree, *Page, FString(), 16, IVUI::Ink, 14.f);

	UHorizontalBox* Actions = Tree.ConstructWidget<UHorizontalBox>();
	Page->AddChild(Actions);
	const FMargin Gap(0.f, 0.f, 12.f, 0.f);
	ReadyButton = IVUI::AddButton(Tree, *Actions, TEXT("Ready"), IVUI::Good, [this]
	{
		if (const AIVPlayerState* Own = GetOwnState())
		{
			GetPlayer()->ServerSetReady(!Own->IsReady());
		}
	});
	IVUI::SetSpacing(*ReadyButton, Gap);
	if (bHost)
	{
		StartButton = IVUI::AddButton(Tree, *Actions, TEXT("Start match"), IVUI::Start, [this] { GetPlayer()->ServerStartMatch(); });
		IVUI::SetSpacing(*StartButton, Gap);
		CountButton = IVUI::AddButton(Tree, *Actions, FString(), IVUI::Panel, [this]
		{
			if (const AIVLobbyGameState* Lobby = GetLobby())
			{
				const int32 Count = Lobby->GetRequiredPlayers();
				GetPlayer()->ServerSetRequiredPlayers(Count <= AIVLobbyGameState::MinTestPlayers ? AIVLobbyGameState::MaxPlayers : Count - 1);
			}
		});
		IVUI::SetSpacing(*CountButton, Gap);
	}
	UIVButton* Leave = IVUI::AddButton(Tree, *Actions, bHost ? TEXT("Close room") : TEXT("Leave"), IVUI::Panel, [this]
	{
		GetGameInstance()->GetSubsystem<UIVSessionSubsystem>()->LeaveGame();
	});
	IVUI::SetSpacing(*Leave, FMargin(0.f));
	Refresh();
	// 不用 NativeTick：窗口被挡住或最小化时它会停，按钮状态就不更新了
	GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &UIVLobbyWidget::Refresh, 0.2f, true);
}

void UIVLobbyWidget::Refresh()
{
	const AIVLobbyGameState* Lobby = GetLobby();
	const AIVPlayerState* Own = GetOwnState();
	if (!Lobby || !Own)
	{
		return;
	}

	for (const FSlotView& View : Slots)
	{
		const AIVPlayerState* Occupant = Lobby->FindOccupant(View.Team, View.StudentRole);
		const bool bMine = Occupant == Own;
		const FString Name = Occupant ? Occupant->GetPlayerName() + (bMine ? TEXT(" (you)") : TEXT("")) + (Occupant->IsReady() ? TEXT(" - READY") : TEXT("")) : FString(TEXT("Empty"));
		View.Occupant->SetText(FText::FromString(Name));
		View.Occupant->SetColorAndOpacity(FSlateColor(!Occupant ? IVUI::Muted : Occupant->IsReady() ? IVUI::ReadyInk : IVUI::Ink));
		View.Button->SetLabel(bMine ? TEXT("Give up role") : Occupant ? TEXT("Taken") : TEXT("Choose"));
		View.Button->SetIsEnabled(bMine || !Occupant);
	}

	PlayersText->SetText(FText::FromString(TEXT("In the room: ") + FString::JoinBy(Lobby->PlayerArray, TEXT(", "),
		[](const APlayerState* Player) { return Player ? Player->GetPlayerName() : FString(); })));
	const FString Blocker = Lobby->GetStartBlocker();
	StatusText->SetText(FText::FromString(!Blocker.IsEmpty() ? Blocker : StartButton ? FString(TEXT("Everyone is ready. You can start!")) : FString(TEXT("Everyone is ready. Waiting for the host to start."))));
	ReadyButton->SetLabel(Own->IsReady() ? TEXT("Not ready") : TEXT("Ready"));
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
