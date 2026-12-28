#include "Online/IVSessionSubsystem.h"

#include "Algo/AllOf.h"
#include "Core/IVTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Dev/IVEditorPlay.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Engine/NetDriver.h"
#include "Kismet/GameplayStatics.h"
#include "Online/IVOnlineRooms.h"
#include "Online/IVRoomCode.h"
#include "Online/OnlineSessionNames.h"
#include "IPAddress.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

namespace
{
	constexpr int32 MaxPlayers = 4;
	// Steam 测试 AppID 480 是全世界共用的，用这个键过滤掉别人的房间
	const FName GameKey(TEXT("IVI_GAME"));
	const FString GameValue(TEXT("IdentityVI_v1"));
	const FName HostNameKey(TEXT("IVI_HOST"));

	/** 系统会用哪个地址上网。UDP 的 Connect 只选路线，不会送出任何数据。 */
	FString FindMainAddress()
	{
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		FUniqueSocket Probe;
		if (Sockets)
		{
			Probe = Sockets->CreateUniqueSocket(NAME_DGram, TEXT("IVRoute"), FNetworkProtocolTypes::IPv4);
		}
		const TSharedPtr<FInternetAddr> Outside = Sockets ? Sockets->GetAddressFromString(TEXT("8.8.8.8")) : nullptr;
		if (!Probe || !Outside)
		{
			return FString();
		}
		Outside->SetPort(53);
		const TSharedRef<FInternetAddr> Own = Sockets->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
		if (!Probe->Connect(*Outside))
		{
			return FString();
		}
		Probe->GetAddress(*Own);
		return Own->ToString(false);
	}

	FString DescribeReason(const FString& Reason)
	{
		if (Reason.Contains(TEXT("RoomFull")))
		{
			return TEXT("That room is full.");
		}
		if (Reason.Contains(TEXT("MatchInProgress")))
		{
			return TEXT("That room is already in a match. Try again when it ends.");
		}
		if (Reason.Contains(TEXT("Timeout")) || Reason.Contains(TEXT("timed out")))
		{
			return TEXT("Connection timed out. Check the room code. If it has 6 letters, you must be on the same Wi-Fi as the host.");
		}
		return TEXT("Disconnected: ") + Reason;
	}
}

void UIVSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UIVSessionSubsystem::HandleNetworkFailure);
		TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &UIVSessionSubsystem::HandleTravelFailure);
	}
}

void UIVSessionSubsystem::Deinitialize()
{
	Online.Reset();
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
		GEngine->OnTravelFailure().Remove(TravelFailureHandle);
	}
	Super::Deinitialize();
}

IOnlineSessionPtr UIVSessionSubsystem::GetSessions() const
{
	return Online::GetSessionInterface(GetWorld());
}

bool UIVSessionSubsystem::IsLan() const
{
	const IOnlineSubsystem* Subsystem = Online::GetSubsystem(GetWorld());
	return !Subsystem || Subsystem->GetSubsystemName() == NULL_SUBSYSTEM;
}

void UIVSessionSubsystem::HostGame()
{
	// PIE has already connected the clients. OpenLevel would disconnect them.
	if (const int32 Players = IVEditorPlay::PlayerCount(GetWorld()))
	{
		if (GetWorld()->GetNetMode() != NM_ListenServer ||
			!GetWorld()->ServerTravel(FString::Printf(TEXT("%s?listen?DevPlayers=%d"), *LobbyMapPath, Players)))
		{
			OnSessionEvent.Broadcast(EIVSessionEvent::HostFailed, TEXT("EditorTravelFailed"));
		}
		return;
	}
	OnlineCode.Reset();
	if (!FIVOnlineRooms::IsConfigured())
	{
		HostNearby();
		return;
	}
	DestroyExistingSession();
	GetOnline().OpenRoom([Weak = TWeakObjectPtr<UIVSessionSubsystem>(this), Request = ++OnlineRequest](const FString& Code)
	{
		UIVSessionSubsystem* Self = Weak.Get();
		if (!Self)
		{
			return;
		}
		if (Request != Self->OnlineRequest)
		{
			Self->GetOnline().CloseRoom();	// 玩家已经按了取消
			return;
		}
		if (Code.IsEmpty())
		{
			Self->HostNearby();	// 连不上网络服务时，同一个 Wi-Fi 仍然能玩
			return;
		}
		Self->OnlineCode = Code;
		UGameplayStatics::OpenLevel(Self->GetWorld(), FName(*Self->LobbyMapPath), true, TEXT("listen"));
	});
}

FIVOnlineRooms& UIVSessionSubsystem::GetOnline()
{
	if (!Online)
	{
		Online = MakeShared<FIVOnlineRooms>();
	}
	return *Online;
}

bool UIVSessionSubsystem::IsOnlineAvailable() const
{
	return FIVOnlineRooms::IsConfigured();
}

void UIVSessionSubsystem::HostNearby()
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::HostFailed, TEXT("NoOnlineSubsystem"));
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		// 上一局的房间还在，先销毁再创建
		DestroyHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
			FOnDestroySessionCompleteDelegate::CreateUObject(this, &UIVSessionSubsystem::HandleOldSessionDestroyed));
		Sessions->DestroySession(NAME_GameSession);
		return;
	}
	CreateSession();
}

void UIVSessionSubsystem::HandleOldSessionDestroyed(FName SessionName, bool bSuccess)
{
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyHandle);
	}
	if (bSuccess)
	{
		CreateSession();
	}
	else
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::HostFailed, TEXT("DestroyOldSessionFailed"));
	}
}

void UIVSessionSubsystem::CreateSession()
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = MaxPlayers;
	Settings.bIsLANMatch = IsLan();
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = false;
	Settings.bUsesPresence = !IsLan();
	Settings.bAllowJoinViaPresence = !IsLan();
	Settings.bUseLobbiesIfAvailable = !IsLan();
	Settings.Set(HostNameKey, GetPlayerName(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(GameKey, GameValue, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
		FOnCreateSessionCompleteDelegate::CreateUObject(this, &UIVSessionSubsystem::HandleSessionCreated));
	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
		OnSessionEvent.Broadcast(EIVSessionEvent::HostFailed, TEXT("CreateSessionFailed"));
	}
}

void UIVSessionSubsystem::HandleSessionCreated(FName SessionName, bool bSuccess)
{
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	}
	if (bSuccess)
	{
		UGameplayStatics::OpenLevel(GetWorld(), FName(*LobbyMapPath), true, TEXT("listen?bIsLanMatch"));	// 登录过 EOS 后，要指明这是局域网房间
	}
	else
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::HostFailed, TEXT("CreateSessionFailed"));
	}
}

void UIVSessionSubsystem::FindGames()
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid())
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::SearchFinished, TEXT("NoOnlineSubsystem"));
		return;
	}

	if (Search.IsValid() && Search->SearchState == EOnlineAsyncTaskState::InProgress)
	{
		return;	// 同时只能有一次搜索，重复发起会丢掉前一次的结果；完成时会照常通知
	}
	Search = MakeShared<FOnlineSessionSearch>();
	Search->MaxSearchResults = 50;
	Search->bIsLanQuery = IsLan();
	if (!IsLan())
	{
		Search->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
		Search->QuerySettings.Set(GameKey, GameValue, EOnlineComparisonOp::Equals);
	}

	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
		FOnFindSessionsCompleteDelegate::CreateUObject(this, &UIVSessionSubsystem::HandleSearchFinished));
	if (!Sessions->FindSessions(0, Search.ToSharedRef()))
	{
		HandleSearchFinished(false);
	}
}

void UIVSessionSubsystem::HandleSearchFinished(bool bSuccess)
{
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);
	}
	if (Search.IsValid())
	{
		// LAN 查询不支持服务器端过滤，这里统一再筛一次
		Search->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& Result)
		{
			FString Value;
			return !Result.IsValid() || !Result.Session.SessionSettings.Get(GameKey, Value) || Value != GameValue;
		});
	}
	OnSessionEvent.Broadcast(EIVSessionEvent::SearchFinished, bSuccess ? FString() : TEXT("SearchFailed"));
}

TArray<FString> UIVSessionSubsystem::GetFoundGameNames() const
{
	TArray<FString> Names;
	if (Search.IsValid())
	{
		for (const FOnlineSessionSearchResult& Result : Search->SearchResults)
		{
			FString HostName;
			Result.Session.SessionSettings.Get(HostNameKey, HostName);
			Names.Add(HostName.IsEmpty() ? Result.Session.OwningUserName : HostName);
		}
	}
	return Names;
}

void UIVSessionSubsystem::JoinFoundGame(int32 Index)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions.IsValid() || !Search.IsValid() || !Search->SearchResults.IsValidIndex(Index))
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, TEXT("InvalidRoom"));
		return;
	}
	DestroyExistingSession();	// 上一个房间异常结束时可能残留，不清掉就无法加入
	FOnlineSessionSearchResult& Result = Search->SearchResults[Index];
	if (!IsLan())
	{
		// Steam 大厅要求这两个标志与房主创建时一致
		Result.Session.SessionSettings.bUsesPresence = true;
		Result.Session.SessionSettings.bUseLobbiesIfAvailable = true;
	}
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
		FOnJoinSessionCompleteDelegate::CreateUObject(this, &UIVSessionSubsystem::HandleJoined));
	if (!Sessions->JoinSession(0, NAME_GameSession, Result))
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
		OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, TEXT("JoinSessionFailed"));
	}
}

void UIVSessionSubsystem::HandleJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	FString Address;
	const IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions.IsValid())
	{
		Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);
	}
	if (Result == EOnJoinSessionCompleteResult::Success && Sessions.IsValid() && Sessions->GetResolvedConnectString(SessionName, Address))
	{
		JoinByAddress(Address);
	}
	else
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, LexToString(Result));
	}
}

void UIVSessionSubsystem::JoinByCode(const FString& Code)
{
	if (const FString Room = FIVOnlineRooms::NormalizeCode(Code); !Room.IsEmpty())
	{
		if (!FIVOnlineRooms::IsConfigured())
		{
			OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, TEXT("OnlineOff"));
			return;
		}
		GetOnline().FindRoom(Room, [Weak = TWeakObjectPtr<UIVSessionSubsystem>(this), Request = ++OnlineRequest](const FString& Address, const FString& Error)
		{
			UIVSessionSubsystem* Self = Weak.Get();
			if (!Self || Request != Self->OnlineRequest)
			{
				return;
			}
			if (Address.IsEmpty())
			{
				Self->OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, Error);
				return;
			}
			Self->DestroyExistingSession();
			Self->JoinByAddress(Address);
		});
		return;
	}
	const FString Address = IVRoomCode::Decode(Code);
	if (Address.IsEmpty())
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, TEXT("InvalidCode"));
		return;
	}
	DestroyExistingSession();
	JoinByAddress(Address);
}

void UIVSessionSubsystem::JoinByAddress(const FString& Address)
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	const FString Trimmed = Address.TrimStartAndEnd();
	// 只接受 主机名或 IP[:端口]，避免把别的内容当成地图或命令打开
	const bool bValid = !Trimmed.IsEmpty() && Algo::AllOf(Trimmed, [](TCHAR Char) { return FChar::IsAlnum(Char) || Char == TEXT('.') || Char == TEXT(':') || Char == TEXT('-') || Char == TEXT('[') || Char == TEXT(']'); });
	if (!Player || !bValid)
	{
		OnSessionEvent.Broadcast(EIVSessionEvent::JoinFailed, TEXT("InvalidAddress"));
		return;
	}
	Player->ClientTravel(Trimmed, TRAVEL_Absolute);
}

void UIVSessionSubsystem::LeaveGame()
{
	DestroyExistingSession();
	LastDisconnectReason.Reset();	// 主动离开，不算异常
	GetGameInstance()->ReturnToMainMenu();
}

void UIVSessionSubsystem::DestroyExistingSession()
{
	++OnlineRequest;	// 还在等的联机请求作废
	OnlineCode.Reset();
	if (Online)
	{
		Online->CloseRoom();
	}
	if (const IOnlineSessionPtr Sessions = GetSessions(); Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

FString UIVSessionSubsystem::ConsumeDisconnectReason()
{
	const FString Reason = MoveTemp(LastDisconnectReason);
	LastDisconnectReason.Reset();
	return Reason.IsEmpty() ? Reason : DescribeReason(Reason);
}

FString UIVSessionSubsystem::GetPlayerName() const
{
#if WITH_EDITOR
	if (IVEditorPlay::PlayerCount(GetWorld()))
	{
		return FString::Printf(TEXT("Player %d"), GetWorld()->GetPackage()->GetPIEInstanceID() + 1);
	}
#endif
	return PlayerName.IsEmpty() ? FString(TEXT("Player")) : PlayerName;
}

void UIVSessionSubsystem::SetPlayerName(const FString& InName)
{
	if (IVEditorPlay::PlayerCount(GetWorld()))
	{
		return;
	}
	PlayerName = InName.TrimStartAndEnd().Left(MaxNameLength);
	SaveConfig();
}

TArray<FString> UIVSessionSubsystem::GetLocalAddresses() const
{
	TArray<FString> Result;
	TArray<TSharedPtr<FInternetAddr>> Addresses;
	if (ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); Sockets && Sockets->GetLocalAdapterAddresses(Addresses))
	{
		for (const TSharedPtr<FInternetAddr>& Address : Addresses)
		{
			const FString Text = Address->ToString(false);
			// 只要能直接输入的 IPv4；169.254 是没连上网络的网卡
			if (Text.Contains(TEXT(".")) && !Text.Contains(TEXT(":")) && !Text.StartsWith(TEXT("127.")) && !Text.StartsWith(TEXT("169.254.")))
			{
				Result.AddUnique(Text);
			}
		}
	}
	// 真正在上网的那张网卡排最前面，虚拟机之类的网卡排后面
	const FString Main = FindMainAddress();
	if (Result.Remove(Main) > 0)
	{
		Result.Insert(Main, 0);
	}
	return Result;
}

FString UIVSessionSubsystem::MakeRoomCode(bool bVpn) const
{
	int32 Port = IVRoomCode::BasePort;
	if (UNetDriver* Driver = GetWorld()->GetNetDriver(); Driver && Driver->GetLocalAddr().IsValid())
	{
		Port = Driver->GetLocalAddr()->GetPort();
	}
	for (const FString& Address : GetLocalAddresses())
	{
		if (IVRoomCode::IsVpn(Address) == bVpn)
		{
			return IVRoomCode::Encode(Address, Port);
		}
	}
	return FString();
}

FString UIVSessionSubsystem::GetRoomCode() const
{
	if (!OnlineCode.IsEmpty())
	{
		return OnlineCode;
	}
	const FString Code = MakeRoomCode(false);
	return Code.IsEmpty() ? MakeRoomCode(true) : Code;
}

FString UIVSessionSubsystem::GetVpnRoomCode() const
{
	if (!OnlineCode.IsEmpty())
	{
		return FString();
	}
	const FString Code = MakeRoomCode(true);
	return Code == GetRoomCode() ? FString() : Code;
}

void UIVSessionSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& ErrorString)
{
	if (World && World != GetWorld())
	{
		return;
	}
	LastDisconnectReason = ErrorString.IsEmpty() ? FString(ETravelFailure::ToString(FailureType)) : ErrorString;
	UE_LOG(LogIV, Warning, TEXT("Travel failure: %s"), *LastDisconnectReason);
	OnSessionEvent.Broadcast(EIVSessionEvent::Disconnected, DescribeReason(LastDisconnectReason));
}

void UIVSessionSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	// 连接建立前就失败（房间满、对局中、超时）时，引擎传来的 World 是空的
	if (World && World != GetWorld())
	{
		return;	// PIE 里多个玩家共用一个引擎，只处理自己的世界
	}
	const bool bAlreadyHasReason = !LastDisconnectReason.IsEmpty();
	if (bAlreadyHasReason)
	{
		return;	// 第一个原因最准确，后面的只是连带关闭
	}
	// 引擎随后会自动返回默认地图；这里保存原因并清理房间，避免下次无法加入
	LastDisconnectReason = ErrorString.IsEmpty() ? FString(ENetworkFailure::ToString(FailureType)) : ErrorString;
	UE_LOG(LogIV, Warning, TEXT("Network failure: %s"), *LastDisconnectReason);
	DestroyExistingSession();
	OnSessionEvent.Broadcast(EIVSessionEvent::Disconnected, DescribeReason(LastDisconnectReason));
}
