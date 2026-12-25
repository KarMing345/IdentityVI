#pragma once

#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "IVMatchHUD.generated.h"

class AIVCharacterBase;
class AIVGameState;
class AIVPlayerState;
class AIVStudentCharacter;
class UFont;

/**
 * 对局 HUD 与结算画面，直接画在 Canvas 上，按 1080p 设计并随窗口高度缩放。
 * 只读复制来的数据；同时负责"状态变化 → 提示文字与 2D 音效"。
 */
UCLASS()
class IDENTITYVI_API AIVMatchHUD : public AHUD
{
	GENERATED_BODY()

public:
	AIVMatchHUD();
	virtual void DrawHUD() override;

private:
	struct FToast
	{
		FString Text;
		FLinearColor Color;
		double EndTime;
	};

	void DetectEvents(const AIVGameState& Match, const AIVPlayerState& Own);
	void DrawTopBar(const AIVGameState& Match, const AIVPlayerState& Own);
	void DrawPlayers(const AIVGameState& Match, const AIVPlayerState& Own);
	void DrawPassword(const AIVPlayerState& Own);
	void DrawNoise(const AIVStudentCharacter& Student);
	void DrawAbilities(const AIVCharacterBase& Character);
	void DrawInteraction(const AIVCharacterBase& Character);
	void DrawCalibration(const AIVStudentCharacter& Student);
	void DrawHeartbeat(const AIVStudentCharacter& Student);
	void DrawTeacherMarkers();
	void DrawSharedMarkers(const AIVGameState& Match, bool bTeacher);
	void DrawToasts();
	void DrawResult(const AIVGameState& Match, const AIVPlayerState& Own);

	// 坐标都是 1080p 设计坐标
	void Label(const FString& Text, float X, float Y, int32 Size, const FLinearColor& Color, bool bCenter = false);
	void Box(float X, float Y, float Width, float Height, const FLinearColor& Color);
	/** 深色底、黄铜描边的面板。 */
	void Panel(float X, float Y, float Width, float Height);
	void Bar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color);
	void Marker(const FVector& Location, const FString& Text, const FLinearColor& Color);
	void AddToast(const FString& Text, const FLinearColor& Color);

	/** Canvas only draws with a UFont; Slate style fonts are silently skipped. */
	UPROPERTY() TObjectPtr<UFont> TextFont;

	float Scale = 1.f;
	float ViewWidth = 1920.f;	// 高度固定为 1080
	TArray<FToast> Toasts;

	EIVMatchPhase SeenPhase = EIVMatchPhase::WaitingForPlayers;
	int32 SeenTerminals = 0;
	int32 SeenEscaped = 0;
	EIVStudentState SeenState = EIVStudentState::Healthy;
	bool bSeenVent = false;
	double NextHeartbeat = 0.0;
	double LastHeartbeat = -10.0;
};
