#include "UI/IVUIKit.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"

UIVButton::UIVButton()
{
	OnClicked.AddDynamic(this, &UIVButton::HandleClicked);
}

void UIVButton::SetLabel(const FString& Text)
{
	Label->SetText(FText::FromString(Text));
}

void UIVButton::HandleClicked()
{
	if (OnPressedFn)
	{
		OnPressedFn();
	}
}

namespace IVUI
{
	FButtonStyle MakeButtonStyle(const FLinearColor& Color)
	{
		const auto Shade = [&Color](float Factor)
		{
			return FSlateRoundedBoxBrush(FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, 1.f), 8.f, FLinearColor(Color.R * 0.55f, Color.G * 0.55f, Color.B * 0.55f, 1.f), 1.5f);
		};
		FButtonStyle Style;
		Style.SetNormal(Shade(1.f));
		Style.SetHovered(Shade(1.18f));
		Style.SetPressed(Shade(0.75f));
		Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.55f, 0.53f, 0.48f, 1.f), 8.f));
		Style.SetNormalPadding(FMargin(16.f, 10.f));
		Style.SetPressedPadding(FMargin(16.f, 11.f, 16.f, 9.f));
		return Style;
	}

	void SetSpacing(UWidget& Child, const FMargin& Margin, bool bFill)
	{
		const FSlateChildSize Size(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
		if (UVerticalBoxSlot* Vertical = Cast<UVerticalBoxSlot>(Child.Slot))
		{
			Vertical->SetPadding(Margin);
			Vertical->SetSize(Size);
		}
		else if (UHorizontalBoxSlot* Horizontal = Cast<UHorizontalBoxSlot>(Child.Slot))
		{
			Horizontal->SetPadding(Margin);
			Horizontal->SetSize(Size);
		}
	}

	UTextBlock* AddText(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, int32 Size, const FLinearColor& Color, float SpaceBelow)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		Block->SetText(FText::FromString(Text));
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Size >= 18 ? "Bold" : "Regular", Size);
		Font.LetterSpacing = Size >= 30 ? 60 : 0;	// 标题拉开字距
		Block->SetFont(Font);
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetAutoWrapText(true);
		Parent.AddChild(Block);
		SetSpacing(*Block, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Block;
	}

	UIVButton* AddButton(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, const FLinearColor& Color, TFunction<void()> OnPressed, float SpaceBelow)
	{
		UIVButton* Button = Tree.ConstructWidget<UIVButton>();
		Button->SetStyle(MakeButtonStyle(Color));
		Button->OnPressedFn = MoveTemp(OnPressed);
		Button->Label = Tree.ConstructWidget<UTextBlock>();
		Button->Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 15));
		// 浅色按钮配深色字，深色按钮配白字
		Button->Label->SetColorAndOpacity(FSlateColor(Color.GetLuminance() > 0.5f ? IVUI::Ink : FLinearColor::White));
		Button->SetLabel(Text);
		Button->AddChild(Button->Label);
		Parent.AddChild(Button);
		SetSpacing(*Button, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Button;
	}

	UEditableTextBox* AddInput(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Hint, float SpaceBelow)
	{
		UEditableTextBox* Input = Tree.ConstructWidget<UEditableTextBox>();
		Input->SetHintText(FText::FromString(Hint));
		Input->WidgetStyle.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 15));
		Input->WidgetStyle.SetPadding(FMargin(10.f, 8.f));
		// 默认样式是浅底浅字，看不清
		const FSlateColor Dark(FLinearColor(0.01f, 0.012f, 0.02f, 1.f));
		Input->WidgetStyle.TextStyle.SetColorAndOpacity(FSlateColor::UseForeground());
		Input->WidgetStyle.SetForegroundColor(Dark);
		Input->WidgetStyle.SetFocusedForegroundColor(Dark);
		Parent.AddChild(Input);
		SetSpacing(*Input, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Input;
	}

	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, float Padding)
	{
		UBorder* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrush(FSlateRoundedBoxBrush(Color, 12.f, IVUI::Trim, 2.5f));
		Border->SetPadding(FMargin(Padding));
		return Border;
	}
}
