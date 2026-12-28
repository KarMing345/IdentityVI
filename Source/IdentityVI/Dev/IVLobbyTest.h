#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Online/IVSessionSubsystem.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "IVLobbyTest.generated.h"

class AIVLobbyGameState;
class AIVPlayerController;
class AIVPlayerState;
class UIVMatchConfig;

/**
 * 菜单 → 大厅 → 对局 → 大厅 → 菜单 的多进程测试，用 Tools/RunLobbyTest.ps1 启动。
 * 命令行 -IVLobbyTest=Host|Find|Ip 决定本进程扮演谁：
 * Host 建房，Find 用局域网搜索加入，Code 输入房间号加入（第二轮中途离开，再尝试闯入进行中的对局）。
 */
UCLASS()
class UIVLobbyTest : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	struct FStep
	{
		FString Name;
		/** 每 0.25 秒调用一次，返回 true 进入下一步。 */
		TFunction<bool()> Run;
	};

	UFUNCTION() void HandleSessionEvent(EIVSessionEvent Event, const FString& Detail);
	bool Tick(float DeltaTime);
	void BuildHostSteps();
	void BuildFindSteps();
	void BuildCodeSteps();
	void CheckRoomCodes();
	static FString GetCodeFile();
	int32 JoinFailures = 0;
	/** 三个进程共用：选位置并准备好。 */
	void AddPickRole(const FString& Name, bool bTeacher);
	bool CheckChosenMap();
	void AddCheckMatch(const FString& Name, bool bTeacher);
	void AddCheckBackInLobby(const FString& Name, bool bTeacher);
	void Expect(bool bCondition, const FString& What);
	void Finish(const FString& Reason);
	/** 每一步里只有第一次调用返回 true。 */
	bool Once();
	/** 只有带画面运行时才截图，存到 Saved/Screenshots。 */
	void TakeShot(const TCHAR* Name) const;
	/** 按界面上的按钮 / 填输入框，确认界面真的接到了功能上。 */
	void Click(const FString& Label);
	class UIVButton* FindButton(const FString& Label) const;
	void TypeInto(const FString& Hint, const FString& Text);
	bool InMenu() const;

	UIVSessionSubsystem& GetSessions() const;
	AIVPlayerController* GetPlayer() const;
	AIVPlayerState* GetOwnState() const;
	AIVLobbyGameState* GetLobby() const;

	TArray<FStep> Steps;
	int32 StepIndex = 0;
	int32 ChosenMap = 0;
	double StepStartTime = 0.0;
	bool bActedThisStep = false;
	bool bFailed = false;
	FString Mode;
	FString LastEventDetail;
	FTSTicker::FDelegateHandle TickHandle;
	UPROPERTY() TObjectPtr<UIVMatchConfig> Config;
};
