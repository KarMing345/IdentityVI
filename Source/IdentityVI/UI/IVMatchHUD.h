#pragma once

#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "IVMatchHUD.generated.h"

class AIVCharacterBase;
class AIVComputerTerminal;
class AIVDetentionChair;
class APostProcessVolume;
class AIVFootprints;
class AIVGameState;
class AIVPlayerState;
class AIVStudentCharacter;
class AIVTeacherCharacter;
class UIVInteractableComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;

/**
 * 对局 HUD 与结算画面，直接画在 Canvas 上，按 1080p 设计并随窗口高度缩放。
 * 只读复制来的数据；同时负责"状态变化 → 提示文字、画面闪光与 2D 音效"。
 */
UCLASS()
class IDENTITYVI_API AIVMatchHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FToast
	{
		FString Text;
		const TCHAR* Icon;
		FLinearColor Color;
		double StartTime;
		bool bBig;
	};

	// ---- 状态变化 ----
	void DetectEvents(const AIVGameState& Match, const AIVPlayerState& Own);
	void AddToast(const FString& Text, const TCHAR* Icon, const FLinearColor& Color, bool bBig = false);
	void Flash(const FLinearColor& Color) { FlashColor = Color; FlashTime = Now; }
	/** 给目前能互动的东西加一层微光，只有自己看得到。 */
	void HighlightTarget(const UIVInteractableComponent* Target);
	/** 老师抱着学生时，所有空的留堂椅发光，隔着墙也看得到；最近的一张是黄色。 */
	void UpdateChairs(const AIVTeacherCharacter* Teacher);

	// ---- 各个区块 ----
	void DrawWaiting();
	void DrawScreenEffects(const AIVStudentCharacter* Student);
	void DrawTopBar(const AIVGameState& Match, const AIVPlayerState& Own);
	void DrawPlayers(const AIVGameState& Match, const AIVPlayerState& Own);
	void DrawPassword(const AIVPlayerState& Own);
	void DrawNoise(const AIVStudentCharacter& Student);
	void DrawAbilities(const AIVCharacterBase& Character);
	void DrawInteraction(const AIVCharacterBase& Character, const AIVPlayerState& Own);
	void DrawCalibration(const AIVStudentCharacter& Student);
	/** 右上角：连线延迟和菜单键。 */
	void DrawPing();
	/** 被抱着：左右轮流点 A / D 挣脱。坐在椅子上：老师在旁边时提示时间变慢。 */
	void DrawCaught(const AIVStudentCharacter& Student);
	/** 准星上的蓄力圈。 */
	void DrawCharge(const AIVTeacherCharacter& Teacher);
	/** 按住技能时的瞄准提示。 */
	void DrawAim(const AIVCharacterBase& Character);
	/** "不准跑"：手掌印飞向学生，留在头上；中招的人看得到还要慢多久。 */
	void DrawSlowed(const AIVStudentCharacter* Own);
	/** 镜头和这个点之间没有墙，画出来不会泄露位置。 */
	bool IsInSight(const FVector& Location, const AActor* Ignored) const;
	/** 开场镜头：黑幕拉开，下面一张角色卡。返回 true = 还在播，其他东西先不画。 */
	bool DrawIntro(const AIVGameState& Match, const AIVPlayerState& Own, const AIVCharacterBase* Character);
	/** 斩杀镜头：黑边、眼镜反光、打中时的闪光和音效。返回 true = 还在播，其他东西先不画。 */
	bool DrawFinisher(const AIVGameState& Match);
	/** 自己在椅子上晕倒：黑边，最后变暗。 */
	bool DrawCollapse(const AIVStudentCharacter* Student);
	void DrawBars(float Alpha);
	void DrawSpectating(const AIVPlayerState& Own);
	void DrawTeacherMarkers();
	/** 隔着墙也看得到的电脑边缘。学生只有最近的一台，老师是全部；Viewer 为空 = 全部关掉。 */
	void UpdateComputers(const AActor* Viewer, bool bTeacher);
	/** 老师靠近时，标出附近能翻的柜台和能推的书车。 */
	void DrawEscapeMarkers(const AIVStudentCharacter& Student);
	/** 平时是右边的小地图；按住 Tab 放大到画面中间。 */
	void DrawMap(const AIVGameState& Match, bool bTeacher);
	void CollectMap();
	void DrawSharedMarkers(const AIVGameState& Match, bool bTeacher);
	void DrawToasts();
	void DrawResult(const AIVGameState& Match, const AIVPlayerState& Own);

	// ---- 绘制工具：坐标都是 1080p 设计坐标，文字的 Y 是垂直中心，Align 0 = 左、0.5 = 中、1 = 右 ----
	float Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.f, bool bBold = true);
	float TextWidth(const FString& Text, float Size, bool bBold = true) const;
	void Picture(const TCHAR* Name, float X, float Y, float Width, float Height, const FLinearColor& Color, const FVector2D& UV0 = FVector2D::ZeroVector, const FVector2D& UV1 = FVector2D::UnitVector);
	void Icon(const TCHAR* Name, float CenterX, float CenterY, float Size, const FLinearColor& Color, float Degrees = 0.f);
	/** 圆角矩形：把一张贴图切成九块。 */
	void NineSlice(const TCHAR* Name, float X, float Y, float Width, float Height, float Corner, const FLinearColor& Color);
	void Round(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Color);
	/** 纯色方块，没有圆角。 */
	void Block(float X, float Y, float Width, float Height, const FLinearColor& Color);
	/** 深色玻璃底、细描边、柔和阴影。 */
	void Panel(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Outline);
	void Disc(float CenterX, float CenterY, float Radius, const FLinearColor& Color);
	void Ring(float CenterX, float CenterY, float Radius, const FLinearColor& Color);
	/** 从正上方顺时针扫过 Ratio 圈；Name 是圆形贴图（Circle 或 Ring）。 */
	void Sweep(const TCHAR* Name, float CenterX, float CenterY, float Radius, float Ratio, const FLinearColor& Color);
	void Bar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color);
	/** 键盘按键，返回宽度。 */
	float KeyWidth(const FString& Text, float Size) const;
	float Key(const FString& Text, float X, float CenterY, float Size, bool bDown = false);
	void Portrait(const AIVPlayerState& State, float CenterX, float CenterY, float Radius, const FLinearColor& Edge, float Brightness = 1.f);
	/** bClamp：不在画面里时贴在边缘并指出方向。bPulse：扩散的圆圈。 */
	void Marker(const FVector& Location, const TCHAR* IconName, const FString& Text, const FLinearColor& Color, bool bClamp, bool bPulse = false);

	float Scale = 1.f;
	float ViewWidth = 1920.f;	// 高度固定为 1080
	float Opacity = 1.f;		// 乘到之后所有绘制上，用来做淡入淡出
	double Now = 0.0;
	TArray<FToast> Toasts;

	EIVMatchPhase SeenPhase = EIVMatchPhase::WaitingForPlayers;
	double PhaseTime = 0.0;
	float SeenIntro = -1.f;
	float SeenFinisher = 0.f;
	bool bSeenLastStand = false;
	int32 SeenTerminals = 0;
	int32 SeenEscaped = 0;
	int32 SeenHits = 0;
	int32 SeenSecond = 0;
	EIVStudentState SeenState = EIVStudentState::Healthy;
	TArray<int32> SeenDigits;
	double DigitTime[8] = {};
	bool bSeenVent = false;
	double SeenCalibration = -100.0;
	float SeenCooldown[2] = {};
	double ReadyTime[2] = { -10.0, -10.0 };
	float ShownNoise = 0.f;
	double NextHeartbeat = 0.0;
	double LastHeartbeat = -10.0;
	FLinearColor FlashColor = FLinearColor::Transparent;
	double FlashTime = -10.0;

	/** 地图上的墙和书架（世界坐标），进场时从带标签的碰撞盒收集一次。 */
	TArray<FBox2D> MapWalls;
	TArray<FBox2D> MapShelves;
	FBox2D MapBounds = FBox2D(ForceInit);

	UPROPERTY() TObjectPtr<UMaterialInterface> HighlightMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> NearChairGlow;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FarChairGlow;
	/** 正在发光的椅子。 */
	TArray<TWeakObjectPtr<AIVDetentionChair>> GlowingChairs;
	/** 只在自己画面上生效的描边（M_Outline）。 */
	UPROPERTY() TObjectPtr<APostProcessVolume> OutlineEffect;
	TWeakObjectPtr<const AIVComputerTerminal> NearComputer;
	UPROPERTY() TObjectPtr<AIVFootprints> Footprints;
	TWeakObjectPtr<AActor> Highlighted;
	TArray<TWeakObjectPtr<UMeshComponent>> HighlightedMeshes;
};
