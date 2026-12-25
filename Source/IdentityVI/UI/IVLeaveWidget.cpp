#include "UI/IVLeaveWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Online/IVSessionSubsystem.h"
#include "UI/IVUIKit.h"

void UIVLeaveWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	UWidgetTree& Tree = *WidgetTree;
	UOverlay* Page = Tree.ConstructWidget<UOverlay>();
	Tree.RootWidget = Page;
	UBorder* Dim = Tree.ConstructWidget<UBorder>();
	Dim->SetBrushColor(FLinearColor(0.002f, 0.004f, 0.014f, 0.72f));
	Dim->SetHorizontalAlignment(HAlign_Center);
	Dim->SetVerticalAlignment(VAlign_Center);
	UOverlaySlot* MainSlot = Page->AddChildToOverlay(Dim);
	MainSlot->SetHorizontalAlignment(HAlign_Fill);
	MainSlot->SetVerticalAlignment(VAlign_Fill);
	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(460.f);
	Dim->AddChild(Size);
	UBorder* Panel = IVUI::MakePanel(Tree, IVUI::Glass, FMargin(32.f, 28.f), 26.f, IVUI::Lamp);
	Size->AddChild(Panel);
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	Panel->AddChild(Box);

	const bool bHost = GetWorld()->GetNetMode() != NM_Client;
	IVUI::AddText(Tree, *Box, TEXT("Taking a break?"), 26, IVUI::Lamp, 6.f, true);
	IVUI::AddText(Tree, *Box, bHost ? TEXT("The match keeps running. You are the host: leaving ends it for everyone.") : TEXT("The match keeps running while this is open."), 13, IVUI::TextColor, 20.f);
	UWidget* Guide = IVUI::AddModal(Tree, *Page, TEXT("How to play"), 1120.f, [&Tree](UVerticalBox& Fill) { IVUI::FillGuide(Tree, Fill); });
	UWidget* Options = IVUI::AddModal(Tree, *Page, TEXT("Settings"), 620.f, [&Tree](UVerticalBox& Fill) { IVUI::FillSettings(Tree, Fill); });
	IVUI::AddButton(Tree, *Box, TEXT("Keep playing"), IVUI::Lamp, [this] { Close(); }, 10.f, TEXT("IconPlay"), 17);
	IVUI::AddButton(Tree, *Box, TEXT("How to play"), IVUI::Raised, [Guide] { Guide->SetVisibility(ESlateVisibility::Visible); }, 10.f, TEXT("IconBook"));
	IVUI::AddButton(Tree, *Box, TEXT("Settings"), IVUI::Raised, [Options] { Options->SetVisibility(ESlateVisibility::Visible); }, 10.f, TEXT("IconSettings"));
	IVUI::AddButton(Tree, *Box, TEXT("Leave"), IVUI::Coral, [this]
	{
		GetGameInstance()->GetSubsystem<UIVSessionSubsystem>()->LeaveGame();
	}, 0.f, TEXT("IconLeave"));
}

void UIVLeaveWidget::Open()
{
	AddToViewport(100);
	APlayerController* Player = GetOwningPlayer();
	// 用 GameAndUI，再按一次 Esc 仍能关闭
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Player->SetInputMode(Mode);
	Player->SetShowMouseCursor(true);
}

void UIVLeaveWidget::Close()
{
	RemoveFromParent();
	APlayerController* Player = GetOwningPlayer();
	Player->SetInputMode(FInputModeGameOnly());
	Player->SetShowMouseCursor(false);
}
