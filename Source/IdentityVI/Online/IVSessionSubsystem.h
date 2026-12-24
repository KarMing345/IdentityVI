#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSessionSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "IVSessionSubsystem.generated.h"

UENUM(BlueprintType)
enum class EIVSessionEvent : uint8
{
	HostFailed,
	SearchFinished,
	JoinFailed,
	Disconnected
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIVSessionEventSignature, EIVSessionEvent, Event, const FString&, Detail);

/** 房间功能的唯一入口。UI 不需要知道底层是 LAN 还是 Steam。 */
UCLASS()
class IDENTITYVI_API UIVSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UPROPERTY(BlueprintAssignable) FIVSessionEventSignature OnSessionEvent;

	UFUNCTION(BlueprintCallable, Category = "IV|Session") void HostGame();
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void FindGames();
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void JoinFoundGame(int32 Index);
	/** 演示现场的保底方案：直接用主机 IP 加入，不经过任何搜索。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void JoinByAddress(const FString& Address);
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void LeaveGame();

	/** 搜索结果的房主名字，下标用于 JoinFoundGame。 */
	UFUNCTION(BlueprintPure, Category = "IV|Session") TArray<FString> GetFoundGameNames() const;

	/** 上次断线原因，主菜单显示后可忽略。 */
	UPROPERTY(BlueprintReadOnly, Category = "IV|Session") FString LastDisconnectReason;

private:
	IOnlineSessionPtr GetSessions() const;
	bool IsLan() const;
	void CreateSession();
	void HandleSessionCreated(FName SessionName, bool bSuccess);
	void HandleOldSessionDestroyed(FName SessionName, bool bSuccess);
	void HandleSearchFinished(bool bSuccess);
	void HandleJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString);

	FString LobbyMapPath = TEXT("/Game/IVI/Maps/L_Lobby");
	TSharedPtr<FOnlineSessionSearch> Search;
	FDelegateHandle CreateHandle;
	FDelegateHandle DestroyHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle NetworkFailureHandle;
};
