#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameMode.h"
#include "IVGameMode.generated.h"

class AIVComputerTerminal;
class AIVGameState;
class AIVPlayerState;
class AIVStudentCharacter;
class AIVTeacherCharacter;
class AIVVent;
class UIVMatchConfig;

/**
 * 对局规则。只存在于服务器，密码也只保存在这里。
 * 场景物件和角色发生事件时调用本类的 Handle... 函数，由这里决定胜负。
 */
UCLASS()
class IDENTITYVI_API AIVGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AIVGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void Logout(AController* Exiting) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	/** Never reuse the spot picked at login: teams were not known yet. */
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }

	void HandleTerminalCompleted(const AIVComputerTerminal* Terminal, const TArray<AIVPlayerState*>& Contributors);
	void HandleStudentStateChanged(AIVStudentCharacter* Student, EIVStudentState NewState);

	/** 老师关上了通风口；过一段时间换位置重开。 */
	void HandleVentClosed();

	bool IsPasswordDigitCorrect(int32 Index, int32 Digit) const;
	int32 GetPasswordLength() const { return Password.Num(); }

	/** 没有人能救的最后一名学生。 */
	bool IsLastStudent(const AIVStudentCharacter& Student) const;
	/** 老师对最后一名学生按下 E：播斩杀，然后结算。 */
	void StartFinisher(AIVTeacherCharacter& Teacher, AIVStudentCharacter& Student);

	void RevealToTeacher(const FVector& Location, float Seconds, EIVRevealReason Reason, AIVStudentCharacter* Who = nullptr) const;
	AIVTeacherCharacter* GetTeacher() const;

	/** 纯函数，方便单独测试。 */
	static EIVMatchResult CalculateResult(int32 EscapedCount);

protected:
	virtual bool ReadyToStartMatch_Implementation() override;
	virtual void HandleMatchHasStarted() override;
	virtual void HandleMatchIsWaitingToStart() override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") TObjectPtr<UIVMatchConfig> MatchConfig;
	UPROPERTY(EditDefaultsOnly, Category = "IV") TSubclassOf<AIVTeacherCharacter> TeacherClass;
	UPROPERTY(EditDefaultsOnly, Category = "IV") TSubclassOf<AIVStudentCharacter> StudentClass;
	/** 开局所需人数。测试时可在地图 URL 加 ?DevPlayers=2 来降低。 */
	UPROPERTY(EditDefaultsOnly, Category = "IV") int32 RequiredPlayers = 4;
	UPROPERTY(EditDefaultsOnly, Category = "IV") FString LobbyMapPath = TEXT("/Game/IVI/Maps/L_Lobby");

private:
	void AssignMissingTeams();
	void GeneratePassword();
	void SelectTerminals();
	void BeginDecoding();
	void HandleTimeUp();
	void CheckEndConditions(const APlayerState* Leaving = nullptr);
	/** 没有人能行动了，但还有人倒地：留下最后倒地的那名给老师斩杀，其他人淘汰。返回 false = 没有这样的人。 */
	bool BeginLastStand(const APlayerState* Leaving);
	void BeginClosing();
	void CompleteFinisher();
	void EliminateRemainingStudents(const AIVStudentCharacter* Except = nullptr);
	void FinishMatch(EIVMatchResult Result);
	void UpdateVents();
	void ReturnToLobby();
	void HandleWaitTimeout();
	AIVGameState* GetIVGameState() const;

	TArray<int32> Password;
	UPROPERTY() TArray<TObjectPtr<AIVComputerTerminal>> ActiveTerminals;
	UPROPERTY() TArray<TObjectPtr<AActor>> UsedPlayerStarts;
	bool bEliminatingRemaining = false;
	bool bFromLobby = false;
	/** 从哪张地图来的（IVMaps::All 的下标），回大厅时带回去。 */
	int32 MapIndex = 0;
	FTimerHandle PhaseTimer;
	FTimerHandle MatchTimer;
	FTimerHandle VentTimer;
	double NextVentTime = 0.0;
	UPROPERTY() TObjectPtr<AIVVent> LastVent;
};
