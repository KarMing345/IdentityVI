#include "UI/IVUIKit.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Containers/Ticker.h"
#include "Core/IVFeedback.h"
#include "Core/IVSettings.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"

namespace
{
	FButtonStyle MakeButtonStyle(const FLinearColor& Color)
	{
		constexpr float Radius = 14.f;
		const auto Shade = [&Color](float Factor, float Edge)
		{
			const auto Mix = [&Color](float Amount) { return FLinearColor(FMath::Min(1.f, Color.R * Amount), FMath::Min(1.f, Color.G * Amount), FMath::Min(1.f, Color.B * Amount), Color.A); };
			return FSlateRoundedBoxBrush(Mix(Factor), Radius, Mix(Factor * Edge), 2.f);
		};
		FButtonStyle Style;
		Style.SetNormal(Shade(1.f, 1.5f));
		Style.SetHovered(Shade(1.22f, 2.f));
		Style.SetPressed(Shade(0.7f, 1.f));
		Style.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.03f, 0.045f, 0.09f, 0.75f), Radius, FLinearColor(0.06f, 0.09f, 0.17f, 0.8f), 2.f));
		Style.SetNormalPadding(FMargin(18.f, 11.f));
		Style.SetPressedPadding(FMargin(18.f, 13.f, 18.f, 9.f));
		return Style;
	}

	FLinearColor TextOn(const FLinearColor& Color)
	{
		return Color.A > 0.5f && Color.GetLuminance() > 0.35f ? IVUI::Ink : IVUI::TextColor;
	}

	template <typename AssetType>
	AssetType* LoadForever(const FString& Path)
	{
		AssetType* Asset = LoadObject<AssetType>(nullptr, *Path);
		if (Asset)
		{
			Asset->AddToRoot();	// 界面每帧都要用，不让切换地图时回收
		}
		return Asset;
	}
}

// ---------------------------------------------------------------- 按钮

UIVButton::UIVButton()
{
	OnClicked.AddDynamic(this, &UIVButton::HandleClicked);
	OnHovered.AddDynamic(this, &UIVButton::HandleHovered);
	OnUnhovered.AddDynamic(this, &UIVButton::HandleUnhovered);
}

void UIVButton::SetLabel(const FString& Text)
{
	Label->SetText(FText::FromString(Text));
}

void UIVButton::SetLook(const FLinearColor& Color)
{
	if (Color.Equals(LookColor))
	{
		return;
	}
	LookColor = Color;
	SetStyle(MakeButtonStyle(Color));
	Label->SetColorAndOpacity(FSlateColor(TextOn(Color)));
	if (Icon)
	{
		Icon->SetColorAndOpacity(TextOn(Color));
	}
}

void UIVButton::HandleClicked()
{
	IVFeedback::Play2D(this, TEXT("Click"), 0.6f);
	if (OnPressedFn)
	{
		OnPressedFn();
	}
}

void UIVButton::HandleHovered()
{
	IVFeedback::Play2D(this, TEXT("Hover"), 0.35f);
	AnimateTo(1.03f);
}

void UIVButton::HandleUnhovered()
{
	AnimateTo(1.f);
}

void UIVButton::AnimateTo(float InTarget)
{
	HoverTarget = InTarget;
	if (bAnimating)
	{
		return;
	}
	bAnimating = true;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
	{
		HoverScale = FMath::FInterpTo(HoverScale, HoverTarget, DeltaTime, 18.f);
		bAnimating = !FMath::IsNearlyEqual(HoverScale, HoverTarget, 0.001f);
		SetRenderScale(FVector2D(bAnimating ? HoverScale : HoverTarget));
		return bAnimating;
	}));
}

namespace IVUI
{
	TConstArrayView<FRoleLook> GetRoles()
	{
		static const FRoleLook Roles[] = {
			{ EIVTeam::Teacher, EIVStudentRole::None, TEXT("Guru Disiplin"), TEXT("FaceTeacher"), Coral, TEXT("Two hits put a student down"), TEXT("Roll call: see running students"), TEXT("IconRollCall"), TEXT("No running! Slows your target"), TEXT("IconNoRunning") },
			{ EIVTeam::Student, EIVStudentRole::Scholar, TEXT("Scholar"), TEXT("FaceScholar"), Sky, TEXT("Hacks 15% faster"), TEXT("Focus: easier timing checks"), TEXT("IconFocus"), TEXT(""), TEXT("") },
			{ EIVTeam::Student, EIVStudentRole::Athlete, TEXT("Athlete"), TEXT("FaceAthlete"), Orange, TEXT("Vaults 15% faster"), TEXT("Sprint for 3 seconds"), TEXT("IconSprint"), TEXT(""), TEXT("") },
			{ EIVTeam::Student, EIVStudentRole::Monitor, TEXT("Monitor"), TEXT("FaceMonitor"), Teal, TEXT("Heals and rescues 25% faster"), TEXT("Cover: speeds up a teammate"), TEXT("IconCover"), TEXT(""), TEXT("") },
		};
		return Roles;
	}

	const FRoleLook& GetRole(EIVTeam Team, EIVStudentRole StudentRole)
	{
		for (const FRoleLook& Look : GetRoles())
		{
			if (Look.Team == Team && (Team == EIVTeam::Teacher || Look.StudentRole == StudentRole))
			{
				return Look;
			}
		}
		return GetRoles()[1];
	}

	UTexture2D* Picture(const TCHAR* Name)
	{
		static TMap<FString, UTexture2D*> Loaded;
		UTexture2D*& Texture = Loaded.FindOrAdd(Name);
		if (!Texture)
		{
			Texture = LoadForever<UTexture2D>(FString::Printf(TEXT("/Game/IVI/UI/T_%s.T_%s"), Name, Name));
		}
		return Texture;
	}

	UFont* Font()
	{
		static UFont* Loaded = nullptr;
		if (!Loaded)
		{
			Loaded = LoadForever<UFont>(TEXT("/Game/IVI/UI/F_UI.F_UI"));
		}
		return Loaded;
	}

	FSlateFontInfo TextFont(float Size, bool bBold)
	{
		return FSlateFontInfo(Font(), Size, bBold ? TEXT("Bold") : TEXT("Regular"));
	}

	void SetSpacing(UWidget& Child, const FMargin& Margin, bool bFill, EVerticalAlignment VerticalAlign)
	{
		const FSlateChildSize Size(bFill ? ESlateSizeRule::Fill : ESlateSizeRule::Automatic);
		if (UVerticalBoxSlot* Vertical = Cast<UVerticalBoxSlot>(Child.Slot))
		{
			Vertical->SetPadding(Margin);
			Vertical->SetSize(Size);
			Vertical->SetVerticalAlignment(VerticalAlign);
		}
		else if (UHorizontalBoxSlot* Horizontal = Cast<UHorizontalBoxSlot>(Child.Slot))
		{
			Horizontal->SetPadding(Margin);
			Horizontal->SetSize(Size);
			Horizontal->SetVerticalAlignment(VerticalAlign);
		}
	}

	void SetReveal(UWidget& Target, float Seconds, float Delay, const FVector2D& From)
	{
		constexpr float Duration = 0.45f;
		const float Alpha = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Seconds - Delay) / Duration, 0.f, 1.f), 3.f);
		Target.SetRenderOpacity(Alpha);
		Target.SetRenderTranslation(From * (1.f - Alpha));
	}

	UTextBlock* AddText(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, int32 Size, const FLinearColor& Color, float SpaceBelow, bool bBold)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		Block->SetText(FText::FromString(Text));
		Block->SetFont(TextFont(Size, bBold));
		Block->SetColorAndOpacity(FSlateColor(Color));
		Block->SetAutoWrapText(Parent.IsA<UVerticalBox>());
		Parent.AddChild(Block);
		SetSpacing(*Block, FMargin(0.f, 0.f, 0.f, SpaceBelow), false, Parent.IsA<UHorizontalBox>() ? VAlign_Center : VAlign_Fill);
		return Block;
	}

	UImage* AddImage(UWidgetTree& Tree, UPanelWidget& Parent, const TCHAR* Name, const FVector2D& Size, const FLinearColor& Color)
	{
		UImage* Image = Tree.ConstructWidget<UImage>();
		FSlateBrush Brush = Image->GetBrush();	// 尺寸要写进笔刷：SetDesiredSizeOverride 在控件显示前调用没有作用
		Brush.SetResourceObject(Picture(Name));
		Brush.SetImageSize(Size);
		Image->SetBrush(Brush);
		Image->SetColorAndOpacity(Color);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		Parent.AddChild(Image);
		SetSpacing(*Image, FMargin(0.f), false, VAlign_Center);
		if (UVerticalBoxSlot* Slot = Cast<UVerticalBoxSlot>(Image->Slot))
		{
			Slot->SetHorizontalAlignment(HAlign_Left);
		}
		return Image;
	}

	UHorizontalBox* AddRow(UWidgetTree& Tree, UPanelWidget& Parent, float SpaceBelow)
	{
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		Parent.AddChild(Row);
		SetSpacing(*Row, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Row;
	}

	const TCHAR* GetKeyIcon(const FString& Key)
	{
		return Key == TEXT("Left click") ? TEXT("IconMouseLeft") : Key == TEXT("Right click") ? TEXT("IconMouseRight") : nullptr;
	}

	void AddKey(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Key)
	{
		if (const TCHAR* MouseIcon = GetKeyIcon(Key))
		{
			UBorder* Cap = MakePanel(Tree, Paper, FMargin(4.f, 3.f), 7.f, FLinearColor(0.45f, 0.36f, 0.22f, 1.f));
			Parent.AddChild(Cap);
			SetSpacing(*Cap, FMargin(0.f, 0.f, 10.f, 0.f), false, VAlign_Center);
			AddImage(Tree, *Cap, MouseIcon, FVector2D(24.f), Ink);
			return;
		}
		UBorder* Cap = MakePanel(Tree, Paper, FMargin(9.f, 3.f), 7.f, FLinearColor(0.45f, 0.36f, 0.22f, 1.f));
		Parent.AddChild(Cap);
		SetSpacing(*Cap, FMargin(0.f, 0.f, 10.f, 0.f), false, VAlign_Center);
		AddText(Tree, *Cap, Key, 11, Ink, 0.f, true);
	}

	UIVButton* AddButton(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, const FLinearColor& Color, TFunction<void()> OnPressed, float SpaceBelow, const TCHAR* Icon, int32 Size)
	{
		UIVButton* Button = Tree.ConstructWidget<UIVButton>();
		Button->OnPressedFn = MoveTemp(OnPressed);
		UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>();
		Button->AddChild(Row);
		if (Icon)
		{
			Button->Icon = AddImage(Tree, *Row, Icon, FVector2D(Size * 1.45f));
			SetSpacing(*Button->Icon, FMargin(0.f, 0.f, Text.IsEmpty() ? 0.f : 14.f, 0.f), false, VAlign_Center);
		}
		Button->Label = AddText(Tree, *Row, Text, Size, IVUI::TextColor, 0.f, true);
		Button->SetLook(Color);
		Parent.AddChild(Button);
		SetSpacing(*Button, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Button;
	}

	UEditableTextBox* AddInput(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Hint, float SpaceBelow)
	{
		UEditableTextBox* Input = Tree.ConstructWidget<UEditableTextBox>();
		Input->SetHintText(FText::FromString(Hint));
		const FLinearColor Field(0.004f, 0.009f, 0.028f, 0.95f);
		Input->WidgetStyle.SetBackgroundImageNormal(FSlateRoundedBoxBrush(Field, 12.f, LineColor, 2.f));
		Input->WidgetStyle.SetBackgroundImageHovered(FSlateRoundedBoxBrush(Field, 12.f, Muted, 2.f));
		Input->WidgetStyle.SetBackgroundImageFocused(FSlateRoundedBoxBrush(Field, 12.f, Lamp, 2.f));
		Input->WidgetStyle.SetBackgroundImageReadOnly(FSlateRoundedBoxBrush(Field, 12.f, LineColor, 2.f));
		Input->WidgetStyle.SetFont(TextFont(15, false));
		Input->WidgetStyle.SetPadding(FMargin(14.f, 11.f));
		Input->WidgetStyle.TextStyle.SetColorAndOpacity(FSlateColor::UseForeground());
		Input->WidgetStyle.SetForegroundColor(FSlateColor(IVUI::TextColor));
		Input->WidgetStyle.SetFocusedForegroundColor(FSlateColor(IVUI::TextColor));
		Input->WidgetStyle.SetReadOnlyForegroundColor(FSlateColor(IVUI::TextColor));
		Parent.AddChild(Input);
		SetSpacing(*Input, FMargin(0.f, 0.f, 0.f, SpaceBelow));
		return Input;
	}

	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, const FMargin& Padding, float Radius, const FLinearColor& Outline)
	{
		UBorder* Border = Tree.ConstructWidget<UBorder>();
		Border->SetBrush(FSlateRoundedBoxBrush(Color, Radius, Outline, Outline.A > 0.f ? 2.f : 0.f));
		Border->SetPadding(Padding);
		return Border;
	}

	UWidget* AddModal(UWidgetTree& Tree, UOverlay& Page, const FString& Title, float Width, TFunctionRef<void(UVerticalBox&)> Fill)
	{
		UBorder* Dim = Tree.ConstructWidget<UBorder>();
		Dim->SetBrushColor(FLinearColor(0.002f, 0.004f, 0.014f, 0.78f));
		Dim->SetHorizontalAlignment(HAlign_Center);
		Dim->SetVerticalAlignment(VAlign_Center);
		UOverlaySlot* DimSlot = Page.AddChildToOverlay(Dim);
		DimSlot->SetHorizontalAlignment(HAlign_Fill);
		DimSlot->SetVerticalAlignment(VAlign_Fill);

		USizeBox* Size = Tree.ConstructWidget<USizeBox>();
		Size->SetWidthOverride(Width);
		Dim->AddChild(Size);
		UBorder* Sheet = MakePanel(Tree, FLinearColor(Glass.R, Glass.G, Glass.B, 0.97f), FMargin(34.f, 28.f), 26.f, Lamp);
		Size->AddChild(Sheet);
		UVerticalBox* Box = Tree.ConstructWidget<UVerticalBox>();
		Sheet->AddChild(Box);
		UHorizontalBox* Header = AddRow(Tree, *Box, 20.f);
		UTextBlock* Heading = AddText(Tree, *Header, Title, 26, Lamp, 0.f, true);
		SetSpacing(*Heading, FMargin(0.f), true, VAlign_Center);
		AddButton(Tree, *Header, FString(), Raised, [Dim] { Dim->SetVisibility(ESlateVisibility::Collapsed); }, 0.f, TEXT("IconCross"), 14);
		Fill(*Box);
		Dim->SetVisibility(ESlateVisibility::Collapsed);
		return Dim;
	}

	void FillGuide(UWidgetTree& Tree, UVerticalBox& Box)
	{
		struct FStep { const TCHAR* Icon; const TCHAR* Title; const TCHAR* Detail; FLinearColor Color; };
		const FStep Steps[] = {
			{ TEXT("IconComputer"), TEXT("Hack 4 computers"), TEXT("Follow the blue markers. Each one gives a digit."), Sky },
			{ TEXT("IconQuiet"), TEXT("Stay quiet"), TEXT("Running fills the noise bar. When it is full, the teacher sees you."), Lamp },
			{ TEXT("IconHelp"), TEXT("Help each other"), TEXT("Heal, and rescue friends from the red chairs."), Mint },
			{ TEXT("IconExit"), TEXT("Type the password"), TEXT("Two or more students must get out."), Teal },
		};
		UHorizontalBox* Cards = AddRow(Tree, Box, 22.f);
		for (const FStep& Step : Steps)
		{
			UBorder* Card = MakePanel(Tree, Raised, FMargin(18.f), 18.f);
			Cards->AddChild(Card);
			SetSpacing(*Card, FMargin(&Step == Steps ? 0.f : 7.f, 0.f, 7.f, 0.f), true);
			UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
			Card->AddChild(Column);
			UImage* Icon = AddImage(Tree, *Column, Step.Icon, FVector2D(44.f), FMath::Lerp(Step.Color, FLinearColor::White, 0.35f));
			SetSpacing(*Icon, FMargin(0.f, 0.f, 0.f, 12.f));
			AddText(Tree, *Column, Step.Title, 15, TextColor, 6.f, true);
			AddText(Tree, *Column, Step.Detail, 12, Muted, 0.f);
		}

		UHorizontalBox* Halves = AddRow(Tree, Box, 0.f);
		const auto Keys = [&](const TCHAR* Title, const FLinearColor& Color, TArrayView<const TPair<const TCHAR*, const TCHAR*>> Rows)
		{
			UVerticalBox* Column = Tree.ConstructWidget<UVerticalBox>();
			Halves->AddChild(Column);
			SetSpacing(*Column, FMargin(6.f, 0.f), true);
			AddText(Tree, *Column, Title, 15, FMath::Lerp(Color, FLinearColor::White, 0.3f), 10.f, true);
			for (const TPair<const TCHAR*, const TCHAR*>& Row : Rows)
			{
				UHorizontalBox* Line = AddRow(Tree, *Column, 8.f);
				AddKey(Tree, *Line, Row.Key);
				AddText(Tree, *Line, Row.Value, 12, TextColor, 0.f);
			}
		};
		const TPair<const TCHAR*, const TCHAR*> Everyone[] = { { TEXT("WASD"), TEXT("Move") }, { TEXT("Mouse"), TEXT("Look around") }, { TEXT("E"), TEXT("Interact. Hold to rescue or heal") }, { TEXT("Tab"), TEXT("Big map") }, { TEXT("Esc"), TEXT("Menu") } };
		const TPair<const TCHAR*, const TCHAR*> Students[] = { { TEXT("Ctrl"), TEXT("Sneak, makes no noise") }, { TEXT("Left click"), TEXT("Hold to hack or open an exit") }, { TEXT("Space"), TEXT("Climb, push a shelf, timing check") }, { TEXT("Q"), TEXT("Your ability. Monitor: hold to aim") }, { TEXT("A D"), TEXT("Tap in turn when caught") }, { TEXT("0-9"), TEXT("Type digits at an exit") } };
		const TPair<const TCHAR*, const TCHAR*> Teachers[] = { { TEXT("Left click"), TEXT("Swing. Hold for a longer reach") }, { TEXT("Q"), TEXT("Roll call") }, { TEXT("F"), TEXT("No running! Hold to aim") }, { TEXT("E"), TEXT("Pick up, seat, climb, kick") } };
		Keys(TEXT("Everyone"), Lamp, Everyone);
		Keys(TEXT("Students"), Sky, Students);
		Keys(TEXT("Guru Disiplin"), Coral, Teachers);
	}

	void FillSettings(UWidgetTree& Tree, UVerticalBox& Box)
	{
		const auto Stepper = [&](const TCHAR* Icon, const TCHAR* Title, TFunction<FString()> Read, TFunction<void(int32)> Step)
		{
			UHorizontalBox* Row = AddRow(Tree, Box, 14.f);
			UImage* Symbol = AddImage(Tree, *Row, Icon, FVector2D(24.f), Muted);
			SetSpacing(*Symbol, FMargin(0.f, 0.f, 14.f, 0.f), false, VAlign_Center);
			UTextBlock* Name = AddText(Tree, *Row, Title, 15);
			SetSpacing(*Name, FMargin(0.f), true, VAlign_Center);
			USizeBox* Size = Tree.ConstructWidget<USizeBox>();
			Size->SetWidthOverride(130.f);
			UTextBlock* Value = AddText(Tree, *Size, Read(), 15, Lamp, 0.f, true);
			Value->SetJustification(ETextJustify::Center);
			const auto Change = [Value, Read, Step](int32 Direction)
			{
				Step(Direction);
				Value->SetText(FText::FromString(Read()));
			};
			AddButton(Tree, *Row, TEXT("-"), Raised, [Change] { Change(-1); }, 0.f);
			Row->AddChild(Size);
			SetSpacing(*Size, FMargin(0.f), false, VAlign_Center);
			AddButton(Tree, *Row, TEXT("+"), Raised, [Change] { Change(1); }, 0.f);
		};
		const auto Percent = [](float Value) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Value * 100.f)); };
		UWidgetTree* Context = &Tree;
		Stepper(TEXT("IconNoise"), TEXT("Volume"), [Percent] { return Percent(UIVSettings::Get().Volume); },
			[Context](int32 Direction) { UIVSettings::Get().ChangeVolume(Context->GetWorld(), Direction * 0.1f); });
		Stepper(TEXT("IconBell"), TEXT("Music"), [Percent] { return Percent(UIVSettings::Get().Music); },
			[Context](int32 Direction) { UIVSettings::Get().ChangeMusic(Context->GetWorld(), Direction * 0.1f); });
		Stepper(TEXT("IconEye"), TEXT("Mouse speed"), [Percent] { return Percent(UIVSettings::Get().MouseSpeed); },
			[](int32 Direction) { UIVSettings::Get().ChangeMouseSpeed(Direction * 0.1f); });
		Stepper(TEXT("IconStar"), TEXT("Graphics"), [] { return UIVSettings::GetQualityName(); }, [](int32 Direction) { UIVSettings::ChangeQuality(Direction); });
		Stepper(TEXT("IconComputer"), TEXT("Window"), [] { return UIVSettings::IsFullscreen() ? TEXT("Full screen") : TEXT("Window"); }, [](int32) { UIVSettings::ToggleFullscreen(); });
		AddText(Tree, Box, TEXT("Changes are saved automatically."), 12, Muted, 0.f);
	}
}
