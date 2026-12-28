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
enum class EIVRevealReason : uint8;
enum class EIVStudentRole : uint8;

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
	/** 校准、技能、噪音、翻越封闭、自我恢复、观战、通风口。需要 4 个进程。 */
	void BuildMechanicsSteps();
	/** 服务器写下每个角色此刻该做什么，各进程读同一个文件（都在本机）。 */
	void GiveOrders(const FString& Orders);
	void TickOrders(AIVPlayerController& Player);
	AIVStudentCharacter* FindStudent(EIVStudentRole Role) const;
	/** 老师在本进程时检查他是否收到暴露标记；老师在别的进程时由那边写日志。 */
	bool TeacherSaw(EIVRevealReason Reason) const;
	bool FindLane(const FVector& AwayFrom, FVector& OutMiddle) const;
	void Shot(const FString& Name) const;
	/** 每个进程都检查：看得到的学生救人或治疗时，是否面向对方。 */
	void CheckFacing();
	TMap<TWeakObjectPtr<AIVStudentCharacter>, double> HelpingSince;
	/** -IVCloseUp：用侧前方的镜头连拍老师和第一个学生，检查动作。 */
	void TickCloseUp();
	/** 斩杀和椅子淘汰：连拍，并在每个进程检查两人站的位置。 */
	void TickScenes(const AIVGameState& Match);
	float LastSceneTime = -1.f;
	bool bSceneChecked = false;
	double NextCloseUp = 0.0;
	int32 CloseUpIndex = 0;
	int32 IntroShots = 0;
	float CloseUpCarrySeconds = 0.f;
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

	bool bMechanics = false;
	bool bSpectateLogged = false;
	bool bDodged = false;
	bool bTapped = false;
	bool bCalibrationShot = false;
	bool bResultShot = false;
	double NextOrderTime = 0.0;
	float LastProgress = 0.f;
	float LargestGain = 0.f;
	float LargestLoss = 0.f;
	float PeakNoise = 0.f;
	double OrdersTime = 0.0;
	bool bCameBack = false;
	bool bHitMidway = false;
	bool bStruggleRight = false;
	bool bWatchedTeacher = false;
	int32 LoggedOutlines = -1;
	bool bPrintsLogged = false;
	bool bSeatedShot = false;
	int32 LimpShots = 0;
	double SeatedTime = 0.0;
	double AimTime = 0.0;
	FString OwnOrders;
	TSet<uint8> LoggedReasons;

	UPROPERTY() TObjectPtr<AIVTeacherCharacter> Teacher;
	UPROPERTY() TArray<TObjectPtr<AIVStudentCharacter>> Students;
	UPROPERTY() TArray<TObjectPtr<AIVComputerTerminal>> Terminals;
	UPROPERTY() TObjectPtr<AIVDetentionChair> Chair;
	UPROPERTY() TObjectPtr<AIVExitDoor> Door;
};
