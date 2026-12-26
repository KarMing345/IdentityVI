#include "Online/IVOnlineRooms.h"

#include "Core/IVTypes.h"
#include "EOSShared.h"
#include "IEOSSDKManager.h"
#include "SocketSubsystemEOS.h"
#include "SocketSubsystemEOSUtils.h"

#include "eos_connect.h"
#include "eos_lobby.h"
#include "eos_sdk.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
	const FString PlatformName(TEXT("IdentityVI"));
	const FString OnlineAlphabet(TEXT("0123456789ABCDEFGHJKMNPQRSTVWXYZ"));
	constexpr const char* Bucket = "IdentityVI_v1";
	constexpr uint32 RoomSize = 4;
	/** 网络不通时 SDK 可能很久才放弃，玩家不该一直等。 */
	constexpr float TimeoutSeconds = 20.f;

	FString LobbyIdFor(const FString& Code)
	{
		return TEXT("IVI-") + Code;
	}

	/** 把 C 风格的回调接到 lambda；每个只会被调用一次。 */
	template <typename InfoType>
	struct TOnce
	{
		TFunction<void(const InfoType&)> Function;

		static void EOS_CALL Run(const InfoType* Info)
		{
			TOnce* Self = static_cast<TOnce*>(Info->ClientData);
			Self->Function(*Info);
			delete Self;
		}
	};

	template <typename InfoType>
	TOnce<InfoType>* Once(TFunction<void(const InfoType&)> Function)
	{
		return new TOnce<InfoType>{ MoveTemp(Function) };
	}

	/**
	 * 这台电脑上是否已有另一个游戏窗口登录过。
	 * Epic 按电脑认人，两个窗口会变成同一个玩家，也就连不上彼此。
	 * 句柄故意不关：要留到游戏结束，后开的窗口才看得到。
	 */
	bool IsAnotherWindowSignedIn()
	{
#if PLATFORM_WINDOWS
		static const bool bAnother = []
		{
			const HANDLE Handle = ::CreateMutexW(nullptr, 0, L"Local\\IdentityVI_OnlinePlayer");
			return Handle && ::GetLastError() == ERROR_ALREADY_EXISTS;
		}();
		return bAnother;
#else
		return false;
#endif
	}

	class FUtils : public ISocketSubsystemEOSUtils
	{
	public:
		virtual EOS_ProductUserId GetLocalUserId() override { return User; }
		virtual FString GetSessionId() override { return FString(); }
		virtual FName GetSubsystemInstanceName() override { return NAME_None; }
		virtual bool IsLoggedIn() override { return User != nullptr; }

		EOS_ProductUserId User = nullptr;
	};
}

class FIVOnlineRoomsImpl : public TSharedFromThis<FIVOnlineRoomsImpl>
{
public:
	~FIVOnlineRoomsImpl()
	{
		if (Platform && ExpiryNotice != EOS_INVALID_NOTIFICATIONID)
		{
			EOS_Connect_RemoveNotifyAuthExpiration(Connect(), ExpiryNotice);
		}
		if (Sockets)
		{
			Sockets->Shutdown();
		}
	}

	bool IsSignedIn() const { return Utils->IsLoggedIn(); }

	void SignIn(TFunction<void(bool)> Done)
	{
		if (IsSignedIn())
		{
			Done(true);
			return;
		}
		Waiting.Add(MoveTemp(Done));
		if (Waiting.Num() > 1)
		{
			return;	// 已经在登录
		}
		if (!Platform)
		{
			IEOSSDKManager* Manager = IEOSSDKManager::Get();
			Platform = Manager && Manager->IsInitialized() ? Manager->CreatePlatform(PlatformName) : nullptr;
		}
		if (!Platform)
		{
			FinishSignIn(nullptr, TEXT("could not start the online service"));
			return;
		}
		if (IsAnotherWindowSignedIn())
		{
			UE_LOG(LogIV, Display, TEXT("Online: another window is signed in on this PC, using a new player"));
			EOS_Connect_DeleteDeviceIdOptions Options = {};
			Options.ApiVersion = EOS_CONNECT_DELETEDEVICEID_API_LATEST;
			EOS_Connect_DeleteDeviceId(Connect(), &Options, Once<EOS_Connect_DeleteDeviceIdCallbackInfo>([Weak = AsWeak()](const EOS_Connect_DeleteDeviceIdCallbackInfo&)
			{
				if (const auto Self = Weak.Pin())
				{
					Self->CreateDeviceId();
				}
			}), &TOnce<EOS_Connect_DeleteDeviceIdCallbackInfo>::Run);
			return;
		}
		CreateDeviceId();
	}

	void OpenRoom(TFunction<void(const FString&)> Done)
	{
		CloseRoom();
		FString Code;
		for (int32 Index = 0; Index < FIVOnlineRooms::CodeLength; ++Index)
		{
			Code.AppendChar(OnlineAlphabet[FMath::RandHelper(OnlineAlphabet.Len())]);
		}
		const FTCHARToUTF8 LobbyId(*LobbyIdFor(Code));
		EOS_Lobby_CreateLobbyOptions Options = {};
		Options.ApiVersion = EOS_LOBBY_CREATELOBBY_API_LATEST;
		Options.LocalUserId = Utils->User;
		Options.MaxLobbyMembers = RoomSize;
		Options.PermissionLevel = EOS_ELobbyPermissionLevel::EOS_LPL_PUBLICADVERTISED;
		Options.BucketId = Bucket;
		Options.bDisableHostMigration = EOS_TRUE;
		Options.LobbyId = LobbyId.Get();
		EOS_Lobby_CreateLobby(Lobby(), &Options, Once<EOS_Lobby_CreateLobbyCallbackInfo>([Weak = AsWeak(), Code, Done](const EOS_Lobby_CreateLobbyCallbackInfo& Info)
		{
			UE_LOG(LogIV, Display, TEXT("Online room: %s"), *LexToString(Info.ResultCode));
			const auto Self = Weak.Pin();
			const bool bCreated = Self && Info.ResultCode == EOS_EResult::EOS_Success;
			if (bCreated)
			{
				Self->OpenLobbyId = LobbyIdFor(Code);
			}
			Done(bCreated ? Code : FString());
		}), &TOnce<EOS_Lobby_CreateLobbyCallbackInfo>::Run);
	}

	void FindRoom(const FString& Code, TFunction<void(const FString&, const FString&)> Done)
	{
		EOS_HLobbySearch Search = nullptr;
		EOS_Lobby_CreateLobbySearchOptions CreateOptions = {};
		CreateOptions.ApiVersion = EOS_LOBBY_CREATELOBBYSEARCH_API_LATEST;
		CreateOptions.MaxResults = 1;
		if (EOS_Lobby_CreateLobbySearch(Lobby(), &CreateOptions, &Search) != EOS_EResult::EOS_Success)
		{
			Done(FString(), TEXT("OnlineFailed"));
			return;
		}
		const FTCHARToUTF8 LobbyId(*LobbyIdFor(Code));
		EOS_LobbySearch_SetLobbyIdOptions IdOptions = {};
		IdOptions.ApiVersion = EOS_LOBBYSEARCH_SETLOBBYID_API_LATEST;
		IdOptions.LobbyId = LobbyId.Get();
		EOS_LobbySearch_SetLobbyId(Search, &IdOptions);

		EOS_LobbySearch_FindOptions FindOptions = {};
		FindOptions.ApiVersion = EOS_LOBBYSEARCH_FIND_API_LATEST;
		FindOptions.LocalUserId = Utils->User;
		EOS_LobbySearch_Find(Search, &FindOptions, Once<EOS_LobbySearch_FindCallbackInfo>([Search, Done](const EOS_LobbySearch_FindCallbackInfo& Info)
		{
			UE_LOG(LogIV, Display, TEXT("Online room search: %s"), *LexToString(Info.ResultCode));
			FString Address;
			if (Info.ResultCode == EOS_EResult::EOS_Success)
			{
				Address = ReadOwner(Search);
			}
			EOS_LobbySearch_Release(Search);
			const bool bAnswered = Info.ResultCode == EOS_EResult::EOS_Success || Info.ResultCode == EOS_EResult::EOS_NotFound;
			Done(Address, !Address.IsEmpty() ? FString() : bAnswered ? TEXT("NoSuchRoom") : TEXT("OnlineFailed"));
		}), &TOnce<EOS_LobbySearch_FindCallbackInfo>::Run);
	}

	void CloseRoom()
	{
		if (OpenLobbyId.IsEmpty() || !Platform)
		{
			return;
		}
		const FTCHARToUTF8 LobbyId(*OpenLobbyId);
		EOS_Lobby_DestroyLobbyOptions Options = {};
		Options.ApiVersion = EOS_LOBBY_DESTROYLOBBY_API_LATEST;
		Options.LocalUserId = Utils->User;
		Options.LobbyId = LobbyId.Get();
		EOS_Lobby_DestroyLobby(Lobby(), &Options, Once<EOS_Lobby_DestroyLobbyCallbackInfo>([](const EOS_Lobby_DestroyLobbyCallbackInfo&) {}), &TOnce<EOS_Lobby_DestroyLobbyCallbackInfo>::Run);
		OpenLobbyId.Reset();
	}

private:
	EOS_HConnect Connect() const { return EOS_Platform_GetConnectInterface(*Platform); }
	EOS_HLobby Lobby() const { return EOS_Platform_GetLobbyInterface(*Platform); }

	/** 房间的主人就是要连接的对象。 */
	static FString ReadOwner(EOS_HLobbySearch Search)
	{
		EOS_LobbySearch_CopySearchResultByIndexOptions CopyOptions = {};
		CopyOptions.ApiVersion = EOS_LOBBYSEARCH_COPYSEARCHRESULTBYINDEX_API_LATEST;
		EOS_HLobbyDetails Details = nullptr;
		if (EOS_LobbySearch_CopySearchResultByIndex(Search, &CopyOptions, &Details) != EOS_EResult::EOS_Success)
		{
			return FString();
		}
		EOS_LobbyDetails_GetLobbyOwnerOptions OwnerOptions = {};
		OwnerOptions.ApiVersion = EOS_LOBBYDETAILS_GETLOBBYOWNER_API_LATEST;
		const EOS_ProductUserId Owner = EOS_LobbyDetails_GetLobbyOwner(Details, &OwnerOptions);
		EOS_LobbyDetails_Release(Details);
		// 要有方括号，引擎才不会把冒号后面当成端口
		return EOS_ProductUserId_IsValid(Owner) ? FString::Printf(TEXT("[EOS:%s]"), *LexToString(Owner)) : FString();
	}

	void CreateDeviceId()
	{
		EOS_Connect_CreateDeviceIdOptions Options = {};
		Options.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST;
		Options.DeviceModel = "PC Windows";
		EOS_Connect_CreateDeviceId(Connect(), &Options, Once<EOS_Connect_CreateDeviceIdCallbackInfo>([Weak = AsWeak()](const EOS_Connect_CreateDeviceIdCallbackInfo& Info)
		{
			const auto Self = Weak.Pin();
			if (!Self)
			{
				return;
			}
			// 这台电脑以前玩过就会是 DuplicateNotAllowed，直接登录即可
			if (Info.ResultCode == EOS_EResult::EOS_Success || Info.ResultCode == EOS_EResult::EOS_DuplicateNotAllowed)
			{
				Self->Login();
			}
			else
			{
				Self->FinishSignIn(nullptr, LexToString(Info.ResultCode));
			}
		}), &TOnce<EOS_Connect_CreateDeviceIdCallbackInfo>::Run);
	}

	void Login()
	{
		EOS_Connect_Credentials Credentials = {};
		Credentials.ApiVersion = EOS_CONNECT_CREDENTIALS_API_LATEST;
		Credentials.Type = EOS_EExternalCredentialType::EOS_ECT_DEVICEID_ACCESS_TOKEN;
		EOS_Connect_UserLoginInfo User = {};
		User.ApiVersion = EOS_CONNECT_USERLOGININFO_API_LATEST;
		User.DisplayName = "Player";	// 必填；玩家在游戏里取的名字不必送给 Epic
		EOS_Connect_LoginOptions Options = {};
		Options.ApiVersion = EOS_CONNECT_LOGIN_API_LATEST;
		Options.Credentials = &Credentials;
		Options.UserLoginInfo = &User;
		EOS_Connect_Login(Connect(), &Options, Once<EOS_Connect_LoginCallbackInfo>([Weak = AsWeak()](const EOS_Connect_LoginCallbackInfo& Info)
		{
			const auto Self = Weak.Pin();
			if (!Self)
			{
				return;
			}
			if (Info.ResultCode == EOS_EResult::EOS_InvalidUser && Info.ContinuanceToken)
			{
				Self->CreateUser(Info.ContinuanceToken);	// 第一次玩
				return;
			}
			Self->FinishSignIn(Info.ResultCode == EOS_EResult::EOS_Success ? Info.LocalUserId : nullptr, LexToString(Info.ResultCode));
		}), &TOnce<EOS_Connect_LoginCallbackInfo>::Run);
	}

	void CreateUser(EOS_ContinuanceToken Token)
	{
		EOS_Connect_CreateUserOptions Options = {};
		Options.ApiVersion = EOS_CONNECT_CREATEUSER_API_LATEST;
		Options.ContinuanceToken = Token;
		EOS_Connect_CreateUser(Connect(), &Options, Once<EOS_Connect_CreateUserCallbackInfo>([Weak = AsWeak()](const EOS_Connect_CreateUserCallbackInfo& Info)
		{
			if (const auto Self = Weak.Pin())
			{
				Self->FinishSignIn(Info.ResultCode == EOS_EResult::EOS_Success ? Info.LocalUserId : nullptr, LexToString(Info.ResultCode));
			}
		}), &TOnce<EOS_Connect_CreateUserCallbackInfo>::Run);
	}

	void FinishSignIn(EOS_ProductUserId User, const FString& Result)
	{
		UE_LOG(LogIV, Display, TEXT("Online sign-in: %s"), *Result);
		if (User && Utils->User && User != Utils->User)
		{
			// 续期时发现后开的窗口换掉了这台电脑的身份：房间是用旧身份开的，不能中途换人
			UE_LOG(LogIV, Warning, TEXT("Online sign-in changed player, keeping the current one"));
			return;
		}
		if (User)
		{
			Utils->User = User;
			if (!Sockets)
			{
				Sockets = MakeUnique<FSocketSubsystemEOS>(Platform, Utils);
				FString Error;
				Sockets->Init(Error);
			}
			if (ExpiryNotice == EOS_INVALID_NOTIFICATIONID)
			{
				// 登录大约一小时过期，对局中要自动续上
				EOS_Connect_AddNotifyAuthExpirationOptions Options = {};
				Options.ApiVersion = EOS_CONNECT_ADDNOTIFYAUTHEXPIRATION_API_LATEST;
				ExpiryNotice = EOS_Connect_AddNotifyAuthExpiration(Connect(), &Options, this, [](const EOS_Connect_AuthExpirationCallbackInfo* Info)
				{
					static_cast<FIVOnlineRoomsImpl*>(Info->ClientData)->Login();
				});
			}
		}
		const TArray<TFunction<void(bool)>> Callbacks = MoveTemp(Waiting);
		Waiting.Reset();
		for (const TFunction<void(bool)>& Callback : Callbacks)
		{
			Callback(User != nullptr);
		}
	}

	IEOSPlatformHandlePtr Platform;
	TSharedRef<FUtils, ESPMode::ThreadSafe> Utils = MakeShared<FUtils, ESPMode::ThreadSafe>();
	TUniquePtr<FSocketSubsystemEOS> Sockets;
	TArray<TFunction<void(bool)>> Waiting;
	EOS_NotificationId ExpiryNotice = EOS_INVALID_NOTIFICATIONID;
	FString OpenLobbyId;
};

FIVOnlineRooms::FIVOnlineRooms()
	: Impl(MakeShared<FIVOnlineRoomsImpl>())
{
}

FIVOnlineRooms::~FIVOnlineRooms() = default;

bool FIVOnlineRooms::IsConfigured()
{
	// 编辑器里点 Play 的几个窗口是同一个设备 ID，不能互相连，所以只用局域网
	if (GIsEditor || FParse::Param(FCommandLine::Get(), TEXT("IVOffline")))
	{
		return false;
	}
	IEOSSDKManager* Manager = IEOSSDKManager::Get();
	const FEOSSDKPlatformConfig* Keys = Manager ? Manager->GetPlatformConfig(PlatformName, true) : nullptr;
	return Keys && !Keys->ProductId.IsEmpty() && !Keys->SandboxId.IsEmpty() && !Keys->DeploymentId.IsEmpty() && !Keys->ClientId.IsEmpty() && !Keys->ClientSecret.IsEmpty();
}

bool FIVOnlineRooms::IsSignedIn() const
{
	return Impl->IsSignedIn();
}

namespace
{
	/** 只让第一个结果生效：正常完成，或等太久。 */
	template <typename... Args>
	TFunction<void(Args...)> WithTimeout(TFunction<void(Args...)> Done, TFunction<void()> OnTimeout)
	{
		const TSharedRef<bool> bFinished = MakeShared<bool>(false);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([bFinished, OnTimeout](float)
		{
			if (!*bFinished)
			{
				*bFinished = true;
				UE_LOG(LogIV, Warning, TEXT("The online service did not answer in time"));
				OnTimeout();
			}
			return false;
		}), TimeoutSeconds);
		return [bFinished, Done](Args... Values)
		{
			if (!*bFinished)
			{
				*bFinished = true;
				Done(Values...);
			}
		};
	}
}

void FIVOnlineRooms::OpenRoom(TFunction<void(const FString&)> Done)
{
	const TFunction<void(const FString&)> Finish = WithTimeout<const FString&>(Done, [Done] { Done(FString()); });
	Impl->SignIn([Weak = Impl->AsWeak(), Finish](bool bOk)
	{
		const auto Self = Weak.Pin();
		if (bOk && Self)
		{
			Self->OpenRoom(Finish);
		}
		else
		{
			Finish(FString());
		}
	});
}

void FIVOnlineRooms::FindRoom(const FString& Code, TFunction<void(const FString&, const FString&)> Done)
{
	const TFunction<void(const FString&, const FString&)> Finish = WithTimeout<const FString&, const FString&>(Done, [Done] { Done(FString(), TEXT("OnlineFailed")); });
	Impl->SignIn([Weak = Impl->AsWeak(), Code, Finish](bool bOk)
	{
		const auto Self = Weak.Pin();
		if (bOk && Self)
		{
			Self->FindRoom(Code, Finish);
		}
		else
		{
			Finish(FString(), TEXT("OnlineFailed"));
		}
	});
}

void FIVOnlineRooms::CloseRoom()
{
	Impl->CloseRoom();
}

FString FIVOnlineRooms::NormalizeCode(const FString& Text)
{
	FString Code;
	for (TCHAR Char : Text.ToUpper())
	{
		if (Char == TEXT('-') || FChar::IsWhitespace(Char))
		{
			continue;
		}
		Char = Char == TEXT('O') ? TEXT('0') : Char == TEXT('I') || Char == TEXT('L') ? TEXT('1') : Char;
		int32 Digit = INDEX_NONE;
		if (!OnlineAlphabet.FindChar(Char, Digit))
		{
			return FString();
		}
		Code.AppendChar(Char);
	}
	return Code.Len() == CodeLength ? Code : FString();
}
