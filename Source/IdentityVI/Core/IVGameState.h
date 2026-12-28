#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameState.h"
#include "IVGameState.generated.h"

class AIVStudentCharacter;
class AIVTeacherCharacter;
class UIVMatchConfig;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIVGameStateChanged);

/** 斩杀：老师和最后一名学生站在哪里、什么时候开始。动作、镜头和音效由每台电脑按同一个时钟自己播。 */
USTRUCT()
struct FIVFinisher
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<AIVTeacherCharacter> Teacher;
	UPROPERTY() TObjectPtr<AIVStudentCharacter> Student;
	/** 两人胶囊体的中心。 */
	UPROPERTY() FVector TeacherPlace = FVector::ZeroVector;
	UPROPERTY() FVector StudentPlace = FVector::ZeroVector;
	/** 学生脚下的地面高度。 */
	UPROPERTY() float Floor = 0.f;
	UPROPERTY() double StartServerTime = 0.0;
};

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

	/** 没有队友能行动时，最后倒地的学生：老师不能再抱起，只能斩杀。 */
	AIVStudentCharacter* GetLastStudent() const { return LastStudent; }
	const FIVFinisher& GetFinisher() const { return Finisher; }
	/** 斩杀播了几秒；还没开始时是负数。播完以后继续增加。 */
	float GetFinisherTime() const { return Finisher.StartServerTime > 0.0 ? static_cast<float>(GetServerWorldTimeSeconds() - Finisher.StartServerTime) : -1.f; }

	/** 放学铃期间老师加速。 */
	bool IsBellRinging() const { return GetServerWorldTimeSeconds() < BellEndServerTime; }

	/** 学生此刻能否破解、开门、救人。 */
	bool IsPlayPhase() const { return Phase == EIVMatchPhase::Decoding || Phase == EIVMatchPhase::ExitPowered; }

	// ---- 以下仅服务器调用 ----
	void SetMatchConfig(const UIVMatchConfig* InConfig) { MatchConfig = InConfig; }
	void SetPhase(EIVMatchPhase InPhase);
	void StartIntro() { IntroStartServerTime = GetServerWorldTimeSeconds(); }
	void SetLastStudent(AIVStudentCharacter* Student) { LastStudent = Student; }
	void StartFinisher(const FIVFinisher& InFinisher) { Finisher = InFinisher; }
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
	UPROPERTY(Replicated) TObjectPtr<AIVStudentCharacter> LastStudent;
	UPROPERTY(Replicated) FIVFinisher Finisher;
};
