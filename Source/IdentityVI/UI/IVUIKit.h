#pragma once

#include "Components/Button.h"
#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "IVUIKit.generated.h"

class UBorder;
class UEditableTextBox;
class UPanelWidget;
class UTextBlock;
class UWidget;
class UWidgetTree;

/** 可以直接绑定 lambda 的按钮。 */
UCLASS()
class UIVButton : public UButton
{
	GENERATED_BODY()

public:
	UIVButton();
	void SetLabel(const FString& Text);

	TFunction<void()> OnPressedFn;
	UPROPERTY() TObjectPtr<UTextBlock> Label;

private:
	UFUNCTION() void HandleClicked();
};

/** 菜单共用的外观。全部用 C++ 生成，正式 UI 可以以后换成 WBP。 */
namespace IVUI
{
	inline const FLinearColor Background(0.f, 0.f, 0.f, 0.f);
	inline const FLinearColor Panel(0.96f, 0.91f, 0.80f, 0.96f);
	inline const FLinearColor Sheet(1.f, 0.97f, 0.89f, 0.88f);
	inline const FLinearColor Accent(0.72f, 0.16f, 0.05f, 1.f);
	inline const FLinearColor Ink(0.035f, 0.045f, 0.085f, 1.f);
	inline const FLinearColor Muted(0.16f, 0.17f, 0.22f, 1.f);
	inline const FLinearColor Teacher(0.80f, 0.17f, 0.12f, 1.f);
	inline const FLinearColor Student(0.17f, 0.50f, 0.78f, 1.f);
	inline const FLinearColor Good(0.16f, 0.52f, 0.27f, 1.f);
	inline const FLinearColor Start(1.f, 0.55f, 0.06f, 1.f);
	inline const FLinearColor ReadyInk(0.02f, 0.30f, 0.09f, 1.f);

	/** 橙黄色描边。 */
	inline const FLinearColor Trim(0.80f, 0.46f, 0.10f, 1.f);

	FButtonStyle MakeButtonStyle(const FLinearColor& Color);

	UTextBlock* AddText(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, int32 Size, const FLinearColor& Color = Ink, float SpaceBelow = 8.f);
	UIVButton* AddButton(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, const FLinearColor& Color, TFunction<void()> OnPressed, float SpaceBelow = 8.f);
	UEditableTextBox* AddInput(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Hint, float SpaceBelow = 8.f);
	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, float Padding);
	/** 统一设置子控件在垂直 / 水平容器里的间距。 */
	void SetSpacing(UWidget& Child, const FMargin& Margin, bool bFill = false);
}
