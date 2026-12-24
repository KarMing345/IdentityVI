#include "Online/IVSessionSubsystem.h"

#include "Core/IVTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"

namespace
{
	constexpr int32 MaxPlayers = 4;
	// Steam 测试 AppID 480 是全世界共用的，用这个键过滤掉别人的房间
	const FName GameKey(TEXT("IVI_GAME"));
	const FString GameValue(TEXT("IdentityVI_v1"));
}

void UIVSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (GEngine)
	{
		NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &UIVSessionSubsystem::HandleNetworkFailure);
	}
}

void UIVSessionSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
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
		UGameplayStatics::OpenLevel(GetWorld(), FName(*LobbyMapPath), true, TEXT("listen"));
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
			Names.Add(Result.Session.OwningUserName);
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

void UIVSessionSubsystem::JoinByAddress(const FString& Address)
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	if (Player && !Address.IsEmpty())
	{
		Player->ClientTravel(Address, TRAVEL_Absolute);
	}
}

void UIVSessionSubsystem::LeaveGame()
{
	if (const IOnlineSessionPtr Sessions = GetSessions(); Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	GetGameInstance()->ReturnToMainMenu();
}

void UIVSessionSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type FailureType, const FString& ErrorString)
{
	if (World != GetWorld())
	{
		return;	// PIE 里多个玩家共用一个引擎，只处理自己的世界
	}
	// 引擎随后会自动返回默认地图；这里保存原因并清理房间，避免下次无法加入
	LastDisconnectReason = ErrorString.IsEmpty() ? FString(ENetworkFailure::ToString(FailureType)) : ErrorString;
	UE_LOG(LogIV, Warning, TEXT("Network failure: %s"), *LastDisconnectReason);
	if (const IOnlineSessionPtr Sessions = GetSessions(); Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	OnSessionEvent.Broadcast(EIVSessionEvent::Disconnected, LastDisconnectReason);
}
