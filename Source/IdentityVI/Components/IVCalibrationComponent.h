#pragma once

#include "Components/ActorComponent.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVCalibrationComponent.generated.h"

class AIVComputerTerminal;
class AIVStudentCharacter;

/**
 * 破解时的指针校准。服务器决定何时出题并处理结果；
 * 指针位置由学生的客户端回报，这样网络延迟不会让人"明明按中却算失败"。
 */
UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVCalibrationComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVCalibrationComponent();
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 专注还能用几次；头上的光球用它。 */
	int32 GetFocusCharges() const { return FocusCharges; }

	// ---- 本地：输入与 UI ----
	void Submit();
	bool IsActive() const { return bLocalActive; }
	/** 指针位置 0–1。 */
	float GetPointer() const;
	float GetZoneStart() const { return ZoneStart; }
	float GetZoneSize() const { return ZoneSize; }
	EIVCalibrationResult GetLastResult() const { return LastResult; }
	double GetLastResultTime() const { return LastResultTime; }

	// ---- 仅服务器 ----
	void SetFocusCharges(int32 Charges) { FocusCharges = static_cast<uint8>(Charges); }
	/** 失败后短暂停修。 */
	bool IsPaused() const;

	/** 判定区正中间的这一部分算完美。 */
	static constexpr float PerfectRatio = 0.3f;

private:
	UFUNCTION(Client, Reliable) void ClientStart(float InZoneStart, float InZoneSize, float InDuration);
	UFUNCTION(Client, Reliable) void ClientFinish(EIVCalibrationResult Result);
	UFUNCTION(Server, Reliable) void ServerSubmit(float Pointer);

	void TickServer();
	void Resolve(EIVCalibrationResult Result);
	void ScheduleNext();
	AIVStudentCharacter& GetStudent() const;

	static constexpr float TickInterval = 0.1f;

	// 本地与服务器各自保存一份题目
	float ZoneStart = 0.f;
	float ZoneSize = 0.f;
	float Duration = 1.f;

	bool bLocalActive = false;
	double LocalStartTime = 0.0;
	EIVCalibrationResult LastResult = EIVCalibrationResult::None;
	double LastResultTime = -100.0;

	UPROPERTY() TObjectPtr<AIVComputerTerminal> Terminal;
	bool bPending = false;
	double NextTime = 0.0;
	double Deadline = 0.0;
	double PausedUntil = 0.0;
	UPROPERTY(Replicated) uint8 FocusCharges = 0;
	FTimerHandle TickTimer;
};
