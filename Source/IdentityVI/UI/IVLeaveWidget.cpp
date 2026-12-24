#include "UI/IVLeaveWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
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
	UBorder* Root = Tree.ConstructWidget<UBorder>();
	Root->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.6f));
	Root->SetHorizontalAlignment(HAlign_Center);
	Root->SetVerticalAlignment(VAlign_Center);
	Tree.RootWidget = Root;
	USizeBox* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(380.f);
	Root->AddChild(Size);
	UBorder* Panel = IVUI::MakePanel(Tree, IVUI::Panel, 24.f);
	Size->AddChild(Panel);
	UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
	Panel->AddChild(Box);

	const bool bHost = GetWorld()->GetNetMode() != NM_Client;
	IVUI::AddText(Tree, *Box, TEXT("Leave the match?"), 22, IVUI::Ink, 6.f);
	IVUI::AddText(Tree, *Box, bHost ? TEXT("You are the host. Leaving ends the match for everyone.") : TEXT("The match keeps running while this is open."), 14, IVUI::Muted, 16.f);
	IVUI::AddButton(Tree, *Box, TEXT("Keep playing"), IVUI::Good, [this] { Close(); });
	IVUI::AddButton(Tree, *Box, TEXT("Leave"), IVUI::Teacher, [this]
	{
		GetGameInstance()->GetSubsystem<UIVSessionSubsystem>()->LeaveGame();
	}, 0.f);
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
