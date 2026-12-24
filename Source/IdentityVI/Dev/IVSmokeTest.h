#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IVSmokeTest.generated.h"

class AIVCharacterBase;
class AIVComputerTerminal;
class AIVDetentionChair;
class AIVExitDoor;
class AIVGameState;
class AIVPlayerController;
class AIVStudentCharacter;
class AIVTeacherCharacter;

/**
 * 多进程联机冒烟测试，只在命令行带 -IVSmoke 时启用（用 Tools/RunSmokeTest.ps1 启动）。
 * 每个进程的本地玩家由自动驾驶操作，走和真人相同的 RPC；
 * 服务器只负责把角色搬到位并检查结果。-IVClientTeacher 让客户端当老师。
 */
UCLASS()
class UIVSmokeTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UIVSmokeTest, STATGROUP_Tickables); }

private:
	struct FStep
	{
		FString Name;
		TFunction<void()> Enter;
		TFunction<bool()> IsDone;
	};

	void ApplyFastConfig(const AIVGameState& Match) const;
	void TickAutopilot(AIVPlayerController& Player);
	void TickServer(AIVGameState& Match);
	void BuildSteps();
	void BuildTeacherWinSteps();
	void AssignTestTeams(AIVGameState& Match) const;
	void CheckSetup();
	void LogLocalSummary(const AIVGameState& Match, const AIVPlayerController& Player) const;
	void Expect(bool bCondition, const FString& What);
	void Finish(const FString& Reason);
	bool PlaceNear(AIVCharacterBase* Character, const FVector& Target, double Radius) const;

	bool bConfigApplied = false;
	bool bTriedWrongDigit = false;
	bool bSummaryLogged = false;
	bool bFinished = false;
	bool bFailed = false;
	double NextAutopilotTime = 0.0;
	double LastDigitTime = 0.0;
	double StepStartTime = 0.0;
	double ExitTime = 0.0;
	int32 LastDigitIndex = INDEX_NONE;
	int32 StepIndex = INDEX_NONE;
	TArray<FStep> Steps;

	UPROPERTY() TObjectPtr<AIVTeacherCharacter> Teacher;
	UPROPERTY() TArray<TObjectPtr<AIVStudentCharacter>> Students;
	UPROPERTY() TArray<TObjectPtr<AIVComputerTerminal>> Terminals;
	UPROPERTY() TObjectPtr<AIVDetentionChair> Chair;
	UPROPERTY() TObjectPtr<AIVExitDoor> Door;
};
