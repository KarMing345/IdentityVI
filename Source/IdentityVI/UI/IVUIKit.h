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
	inline const FLinearColor Background(0.012f, 0.016f, 0.028f, 1.f);
	inline const FLinearColor Panel(0.035f, 0.045f, 0.07f, 1.f);
	inline const FLinearColor Accent(0.85f, 0.55f, 0.12f, 1.f);
	inline const FLinearColor Ink(0.90f, 0.90f, 0.86f, 1.f);
	inline const FLinearColor Muted(0.48f, 0.51f, 0.56f, 1.f);
	inline const FLinearColor Teacher(0.42f, 0.04f, 0.03f, 1.f);
	inline const FLinearColor Student(0.03f, 0.16f, 0.36f, 1.f);
	inline const FLinearColor Good(0.04f, 0.22f, 0.08f, 1.f);
	inline const FLinearColor Start(0.45f, 0.18f, 0.02f, 1.f);
	inline const FLinearColor ReadyInk(0.27f, 0.90f, 0.38f, 1.f);

	FButtonStyle MakeButtonStyle(const FLinearColor& Color);

	UTextBlock* AddText(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, int32 Size, const FLinearColor& Color = Ink, float SpaceBelow = 8.f);
	UIVButton* AddButton(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, const FLinearColor& Color, TFunction<void()> OnPressed, float SpaceBelow = 8.f);
	UEditableTextBox* AddInput(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Hint, float SpaceBelow = 8.f);
	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, float Padding);
	/** 统一设置子控件在垂直 / 水平容器里的间距。 */
	void SetSpacing(UWidget& Child, const FMargin& Margin, bool bFill = false);
}
