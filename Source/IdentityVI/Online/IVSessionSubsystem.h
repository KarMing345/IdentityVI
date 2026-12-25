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
UCLASS(Config = GameUserSettings)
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
	/** 输入房间号直接加入，不经过搜索。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void JoinByCode(const FString& Code);
	/** 内部与测试用；界面上只有房间号。 */
	void JoinByAddress(const FString& Address);
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void LeaveGame();

	/** 搜索结果的房主名字，下标用于 JoinFoundGame。 */
	UFUNCTION(BlueprintPure, Category = "IV|Session") TArray<FString> GetFoundGameNames() const;

	/** 取出并清空上次断线原因（已转成给玩家看的文字）；没有则为空。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Session") FString ConsumeDisconnectReason();

	UFUNCTION(BlueprintPure, Category = "IV|Session") FString GetPlayerName() const;
	/** 会保存到本机，下次启动仍有效。 */
	UFUNCTION(BlueprintCallable, Category = "IV|Session") void SetPlayerName(const FString& InName);

	/** 房主的房间号；没有网络则为空。 */
	UFUNCTION(BlueprintPure, Category = "IV|Session") FString GetRoomCode() const;
	/** 房主开着虚拟局域网（Radmin 等）时，给不在同一个 Wi-Fi 的朋友用的房间号；没有则为空。 */
	UFUNCTION(BlueprintPure, Category = "IV|Session") FString GetVpnRoomCode() const;

	static constexpr int32 MaxNameLength = 16;

private:
	TArray<FString> GetLocalAddresses() const;
	FString MakeRoomCode(bool bVpn) const;
	void DestroyExistingSession();
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString);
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
	FDelegateHandle TravelFailureHandle;
	FString LastDisconnectReason;
	UPROPERTY(Config) FString PlayerName;
};
