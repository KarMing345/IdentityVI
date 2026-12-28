#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameState.h"
#include "IVGameState.generated.h"

class UIVMatchConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIVGameStateChanged);

/** 所有人都能看到的对局信息。UI 从这里读，不要从 GameMode 读。 */
UCLASS()
class IDENTITYVI_API AIVGameState : public AGameState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 阶段、破解数、逃脱数或结果改变时触发（服务器与客户端都会触发）。 */
	UPROPERTY(BlueprintAssignable) FIVGameStateChanged OnMatchInfoChanged;

	const UIVMatchConfig* GetMatchConfig() const { return MatchConfig; }

	UFUNCTION(BlueprintPure, Category = "IV") EIVMatchPhase GetPhase() const { return Phase; }
	UFUNCTION(BlueprintPure, Category = "IV") EIVMatchResult GetResult() const { return Result; }
	UFUNCTION(BlueprintPure, Category = "IV") int32 GetTerminalsCompleted() const { return TerminalsCompleted; }
	UFUNCTION(BlueprintPure, Category = "IV") int32 GetEscapedCount() const { return EscapedCount; }
	/** 距离闭馆还有几秒；未开始时为 0。 */
	UFUNCTION(BlueprintPure, Category = "IV") float GetRemainingSeconds() const;

	/** 开场镜头已经播了几秒；还没开始时是负数。每个角色播多久见 AIVCharacterBase::GetIntroSeconds。 */
	float GetIntroTime() const { return IntroStartServerTime > 0.0 ? static_cast<float>(GetServerWorldTimeSeconds() - IntroStartServerTime) : -1.f; }

	/** 放学铃期间老师加速。 */
	bool IsBellRinging() const { return GetServerWorldTimeSeconds() < BellEndServerTime; }

	/** 学生此刻能否破解、开门、救人。 */
	bool IsPlayPhase() const { return Phase == EIVMatchPhase::Decoding || Phase == EIVMatchPhase::ExitPowered; }

	// ---- 以下仅服务器调用 ----
	void SetMatchConfig(const UIVMatchConfig* InConfig) { MatchConfig = InConfig; }
	void SetPhase(EIVMatchPhase InPhase);
	void StartIntro() { IntroStartServerTime = GetServerWorldTimeSeconds(); }
	void SetMatchEndTime(double InEndServerTime) { MatchEndServerTime = InEndServerTime; }
	void SetBellEndTime(double InEndServerTime) { BellEndServerTime = InEndServerTime; }
	void AddCompletedTerminal();
	void AddEscaped();
	void SetResult(EIVMatchResult InResult);

private:
	UFUNCTION() void OnRep_MatchInfo();

	UPROPERTY(Replicated) TObjectPtr<const UIVMatchConfig> MatchConfig;
	UPROPERTY(ReplicatedUsing = OnRep_MatchInfo) EIVMatchPhase Phase = EIVMatchPhase::WaitingForPlayers;
	UPROPERTY(ReplicatedUsing = OnRep_MatchInfo) EIVMatchResult Result = EIVMatchResult::None;
	UPROPERTY(ReplicatedUsing = OnRep_MatchInfo) int32 TerminalsCompleted = 0;
	UPROPERTY(ReplicatedUsing = OnRep_MatchInfo) int32 EscapedCount = 0;
	/** 复制结束时刻，客户端自己算剩余时间，不用每帧同步。 */
	UPROPERTY(Replicated) double MatchEndServerTime = 0.0;
	UPROPERTY(Replicated) double IntroStartServerTime = 0.0;
	UPROPERTY(Replicated) double BellEndServerTime = 0.0;
};
