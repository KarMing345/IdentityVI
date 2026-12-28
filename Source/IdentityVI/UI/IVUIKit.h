#pragma once

#include "Components/Button.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateTypes.h"
#include "IVUIKit.generated.h"

class UBorder;
class UEditableTextBox;
class UFont;
class UHorizontalBox;
class UImage;
class UOverlay;
class UPanelWidget;
class UTextBlock;
class UTexture2D;
class UVerticalBox;
class UWidget;
class UWidgetTree;

/** 可以直接绑定 lambda 的按钮；鼠标移上去会轻轻放大并有音效。 */
UCLASS()
class UIVButton : public UButton
{
	GENERATED_BODY()

public:
	UIVButton();
	void SetLabel(const FString& Text);
	void SetLook(const FLinearColor& Color);

	TFunction<void()> OnPressedFn;
	UPROPERTY() TObjectPtr<UTextBlock> Label;
	UPROPERTY() TObjectPtr<UImage> Icon;

private:
	UFUNCTION() void HandleClicked();
	UFUNCTION() void HandleHovered();
	UFUNCTION() void HandleUnhovered();
	void AnimateTo(float InTarget);

	float HoverScale = 1.f;
	float HoverTarget = 1.f;
	bool bAnimating = false;
	FLinearColor LookColor = FLinearColor::Transparent;
};

/** 全部界面共用的外观：夜晚图书馆的深蓝底 + 台灯黄。颜色是线性值。 */
namespace IVUI
{
	inline const FLinearColor Night(0.008f, 0.017f, 0.048f, 1.f);
	inline const FLinearColor Glass(0.010f, 0.021f, 0.060f, 0.86f);
	inline const FLinearColor Raised(0.028f, 0.052f, 0.130f, 0.96f);
	inline const FLinearColor LineColor(0.10f, 0.17f, 0.36f, 0.75f);
	inline const FLinearColor Paper(1.f, 0.93f, 0.78f, 1.f);
	inline const FLinearColor Ink(0.012f, 0.018f, 0.045f, 1.f);
	inline const FLinearColor TextColor(1.f, 0.97f, 0.90f, 1.f);
	inline const FLinearColor Muted(0.42f, 0.52f, 0.72f, 1.f);
	inline const FLinearColor Lamp(1.f, 0.56f, 0.10f, 1.f);
	inline const FLinearColor Mint(0.10f, 0.66f, 0.34f, 1.f);
	inline const FLinearColor Coral(0.90f, 0.11f, 0.08f, 1.f);
	inline const FLinearColor Sky(0.07f, 0.36f, 0.90f, 1.f);
	inline const FLinearColor Orange(1.f, 0.30f, 0.03f, 1.f);
	inline const FLinearColor Teal(0.03f, 0.48f, 0.46f, 1.f);

	/** 一个角色在界面上的全部信息，菜单、大厅和 HUD 共用。 */
	struct FRoleLook
	{
		EIVTeam Team;
		EIVStudentRole StudentRole;
		const TCHAR* Name;
		const TCHAR* Face;		// 头像贴图
		FLinearColor Color;
		const TCHAR* Trait;		// 被动加成
		const TCHAR* AbilityQ;
		const TCHAR* IconQ;
		const TCHAR* AbilityF;	// 学生没有，空字符串
		const TCHAR* IconF;
	};
	/** 按大厅从左到右的顺序：老师、学霸、体育生、班长。 */
	TConstArrayView<FRoleLook> GetRoles();
	const FRoleLook& GetRole(EIVTeam Team, EIVStudentRole StudentRole);

	/** /Game/IVI/UI/T_<Name>。读一次后常驻内存。 */
	UTexture2D* Picture(const TCHAR* Name);
	UFont* Font();
	FSlateFontInfo TextFont(float Size, bool bBold);

	UTextBlock* AddText(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, int32 Size, const FLinearColor& Color = TextColor, float SpaceBelow = 8.f, bool bBold = false);
	UImage* AddImage(UWidgetTree& Tree, UPanelWidget& Parent, const TCHAR* Name, const FVector2D& Size, const FLinearColor& Color = FLinearColor::White);
	/** Icon 为空 = 只有文字。 */
	UIVButton* AddButton(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Text, const FLinearColor& Color, TFunction<void()> OnPressed, float SpaceBelow = 8.f, const TCHAR* Icon = nullptr, int32 Size = 15);
	UEditableTextBox* AddInput(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Hint, float SpaceBelow = 8.f);
	UHorizontalBox* AddRow(UWidgetTree& Tree, UPanelWidget& Parent, float SpaceBelow = 8.f);
	/** 像键盘按键的小方块。 */
	/** 鼠标左右键画成图标，不写字；其他按键返回空。 */
	const TCHAR* GetKeyIcon(const FString& Key);
	void AddKey(UWidgetTree& Tree, UPanelWidget& Parent, const FString& Key);
	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, const FMargin& Padding, float Radius = 18.f, const FLinearColor& Outline = LineColor);
	/** 盖住整个画面的弹窗，默认隐藏，自带关闭按钮。返回最外层，用 SetVisibility 打开。 */
	UWidget* AddModal(UWidgetTree& Tree, UOverlay& Page, const FString& Title, float Width, TFunctionRef<void(UVerticalBox&)> Fill);
	void FillGuide(UWidgetTree& Tree, UVerticalBox& Box);
	void FillSettings(UWidgetTree& Tree, UVerticalBox& Box);

	/** 统一设置子控件在垂直 / 水平容器里的间距与对齐。 */
	void SetSpacing(UWidget& Child, const FMargin& Margin, bool bFill = false, EVerticalAlignment Vertical = VAlign_Fill);
	/** 进场动画：0–1 的进度，带缓出。 */
	void SetReveal(UWidget& Target, float Seconds, float Delay, const FVector2D& From);
}
