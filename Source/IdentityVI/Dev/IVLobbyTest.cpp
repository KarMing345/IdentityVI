#include "Dev/IVLobbyTest.h"

#include "Characters/IVStudentCharacter.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Characters/IVTeacherCharacter.h"
#include "Core/IVGameState.h"
#include "Core/IVLobbyGameState.h"
#include "Core/IVMaps.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Online/IVOnlineRooms.h"
#include "Online/IVRoomCode.h"
#include "Online/IVSessionSubsystem.h"
#include "UI/IVUIHUD.h"
#include "UI/IVUIKit.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"

namespace
{
	constexpr double LobbyStepTimeout = 90.0;
}

bool UIVLobbyTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	FString Value;
	return FParse::Value(FCommandLine::Get(), TEXT("IVLobbyTest="), Value);
#endif
}

void UIVLobbyTest::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UIVSessionSubsystem>();
	FParse::Value(FCommandLine::Get(), TEXT("IVLobbyTest="), Mode);

	// 只改本进程内存里的数值，缩短等待
	Config = LoadObject<UIVMatchConfig>(nullptr, TEXT("/Game/IVI/Data/DA_MatchConfig.DA_MatchConfig"));
	if (Config)
	{
		Config->StudentIntroSeconds = 1.f;
		Config->TeacherIntroSeconds = 1.5f;
		Config->MatchSeconds = 14.f;
		Config->ResultSeconds = 2.f;
	}
	if (Mode == TEXT("Host"))
	{
		BuildHostSteps();
	}
	else if (Mode == TEXT("Find"))
	{
		BuildFindSteps();
	}
	else
	{
		BuildCodeSteps();
	}
	StepStartTime = FPlatformTime::Seconds();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UIVLobbyTest::Tick), 0.25f);
}

void UIVLobbyTest::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

bool UIVLobbyTest::Tick(float DeltaTime)
{
	if (!GetWorld() || !GetWorld()->HasBegunPlay())
	{
		return true;
	}
	const double Elapsed = FPlatformTime::Seconds() - StepStartTime;
	if (Steps[StepIndex].Run())
	{
		UE_LOG(LogIV, Display, TEXT("LOBBYTEST ok: %s (%.1fs)"), *Steps[StepIndex].Name, Elapsed);
		StepStartTime = FPlatformTime::Seconds();
		bActedThisStep = false;
		if (++StepIndex == Steps.Num())
		{
			Finish(FString());
			return false;
		}
	}
	else if (Elapsed > LobbyStepTimeout)
	{
		Finish(TEXT("timeout in step: ") + Steps[StepIndex].Name);
		return false;
	}
	return true;
}

void UIVLobbyTest::BuildHostSteps()
{
	Steps.Add({ TEXT("main menu appears"), [this]
	{
		if (InMenu() && FPlatformTime::Seconds() - StepStartTime > 3.0 && Once())
		{
			TakeShot(TEXT("Menu"));
			return false;
		}
		return bActedThisStep;
	} });
	Steps.Add({ TEXT("host creates a room"), [this]
	{
		if (InMenu() && Once())
		{
			TypeInto(TEXT("Player"), TEXT("HostPlayer"));
			Click(TEXT("Host a room"));
		}
		return GetLobby() && GetWorld()->GetNetMode() == NM_ListenServer;
	} });
	Steps.Add({ TEXT("cannot start alone"), [this]
	{
		GetPlayer()->ServerSetRequiredPlayers(3);
		GetPlayer()->ServerStartMatch();
		return GetLobby()->GetRequiredPlayers() == 3 && !GetLobby()->GetStartBlocker().IsEmpty();
	} });
	Steps.Add({ TEXT("room codes survive a round trip, the lobby shows one"), [this]
	{
		CheckRoomCodes();
		const FString Code = IVRoomCode::Format(GetSessions().GetRoomCode());
		bool bShown = false;
		for (TObjectIterator<UTextBlock> It; It; ++It)
		{
			bShown |= It->GetWorld() == GetWorld() && It->GetText().ToString() == Code;
		}
		Expect(Code.Len() >= FIVOnlineRooms::CodeLength && bShown, TEXT("lobby shows the room code"));
		FFileHelper::SaveStringToFile(Code, *GetCodeFile());
		return true;
	} });
	Steps.Add({ TEXT("host opens the map picker"), [this]
	{
		if (Once())
		{
			Expect(GetLobby()->GetMapIndex() == IVMaps::Default, TEXT("a new room starts with the default map"));
			Click(TEXT("Change map"));
		}
		if (FPlatformTime::Seconds() - StepStartTime < 1.5)
		{
			return false;
		}
		TakeShot(TEXT("MapPicker"));
		return true;
	} });
	Steps.Add({ TEXT("host chooses another map"), [this]
	{
		if (FPlatformTime::Seconds() - StepStartTime > 0.7 && Once())
		{
			Click(TEXT("Play here"));
			ChosenMap = GetLobby()->GetMapIndex();
			Expect(ChosenMap != IVMaps::Default, TEXT("the map changed"));
		}
		return bActedThisStep;
	} });
	AddPickRole(TEXT("host picks a student"), false);
	Steps.Add({ TEXT("lobby fills up"), [this]
	{
		if (GetLobby()->PlayerArray.Num() == 3 && GetLobby()->GetStartBlocker().IsEmpty() && Once())
		{
			StepStartTime = FPlatformTime::Seconds();
		}
		if (bActedThisStep && FPlatformTime::Seconds() - StepStartTime > 1.0)
		{
			TakeShot(TEXT("Lobby"));
			return true;
		}
		return false;
	} });
	Steps.Add({ TEXT("all three ready with distinct roles, host starts"), [this]
	{
		const AIVLobbyGameState* Lobby = GetLobby();
		if (Lobby && Lobby->PlayerArray.Num() == 3 && Lobby->GetStartBlocker().IsEmpty() && FindButton(TEXT("Start match")) && Once())
		{
			Expect(Lobby->FindOccupant(EIVTeam::Teacher, EIVStudentRole::None) != nullptr, TEXT("teacher slot is filled"));
			bool bNamed = true;
			for (const APlayerState* Player : Lobby->PlayerArray)
			{
				bNamed &= Player->GetPlayerName().EndsWith(TEXT("Player"));
			}
			Expect(bNamed, TEXT("chosen names are shown"));
			Click(TEXT("Start match"));
		}
		return GetWorld()->GetGameState<AIVGameState>() != nullptr;
	} });
	AddCheckMatch(TEXT("round 1 host"), false);
	Steps.Add({ TEXT("the match is on the chosen map"), [this] { return CheckChosenMap(); } });
	Steps.Add({ TEXT("leave menu opens and closes"), [this]
	{
		if (Once())
		{
			GetPlayer()->ToggleLeaveMenu();
			Expect(GetPlayer()->ShouldShowMouseCursor(), TEXT("leave menu shows the cursor"));
			return false;
		}
		if (FPlatformTime::Seconds() - StepStartTime < 1.0)
		{
			return false;
		}
		TakeShot(TEXT("LeaveMenu"));
		StepStartTime = FPlatformTime::Seconds();
		return true;
	} });
	Steps.Add({ TEXT("match continues after closing it"), [this]
	{
		if (FPlatformTime::Seconds() - StepStartTime < 0.5)
		{
			return false;
		}
		Click(TEXT("Keep playing"));
		Expect(!GetPlayer()->ShouldShowMouseCursor(), TEXT("closing returns control to the game"));
		return true;
	} });
	AddCheckBackInLobby(TEXT("round 1 host"), false);
	Steps.Add({ TEXT("one player leaves, round 2 starts with two"), [this]
	{
		const AIVLobbyGameState* Lobby = GetLobby();
		if (Lobby && Lobby->PlayerArray.Num() == 2)
		{
			GetPlayer()->ServerSetRequiredPlayers(2);
			if (!GetOwnState()->IsReady())
			{
				GetPlayer()->ServerSetReady(true);
			}
			GetPlayer()->ServerStartMatch();
		}
		return GetWorld()->GetGameState<AIVGameState>() != nullptr;
	} });
	AddCheckMatch(TEXT("round 2 host"), false);
	Steps.Add({ TEXT("the choice was kept for round 2"), [this] { return CheckChosenMap(); } });
	AddCheckBackInLobby(TEXT("round 2 host"), false);
	Steps.Add({ TEXT("host closes the room and returns to the menu"), [this]
	{
		if (GetLobby() && FPlatformTime::Seconds() - StepStartTime > 4.0 && Once())
		{
			Click(TEXT("Close room"));
		}
		return InMenu();
	} });
}

void UIVLobbyTest::BuildFindSteps()
{
	Steps.Add({ TEXT("finds the room by LAN search and joins"), [this]
	{
		if (InMenu())
		{
			if (GetSessions().IsOnlineAvailable())
			{
				// 联机房间不在列表里；和另一个客户端错开登录，否则会抢同一个设备 ID
				FString Code;
				const bool bReady = (FDateTime::UtcNow() - IFileManager::Get().GetTimeStamp(*GetCodeFile())).GetTotalSeconds() > 12.0;
				if (bReady && FFileHelper::LoadFileToString(Code, *GetCodeFile()) && Once())
				{
					TypeInto(TEXT("Player"), TEXT("FindPlayer"));
					TypeInto(TEXT("Room code"), Code);
					Click(TEXT("Join"));
				}
				return false;
			}
			const bool bFound = FindButton(TEXT("HostPlayer's room")) != nullptr;
			if (bFound && Once())
			{
				TypeInto(TEXT("Player"), TEXT("FindPlayer"));
				Click(TEXT("HostPlayer's room"));
			}
			else if (!bFound && !bActedThisStep && FMath::Fmod(FPlatformTime::Seconds() - StepStartTime, 8.0) < 0.25)
			{
				GetSessions().FindGames();
			}
		}
		return GetLobby() && GetPlayer() && GetOwnState();
	} });
	AddPickRole(TEXT("client picks the teacher"), true);
	Steps.Add({ TEXT("client cannot start the match itself"), [this]
	{
		GetPlayer()->ServerStartMatch();
		GetPlayer()->ServerSetRequiredPlayers(2);
		GetPlayer()->ServerSetMap(IVMaps::Default);	// 房主会检查地图没被改掉
		return GetLobby() && FPlatformTime::Seconds() - StepStartTime > 1.0 && GetLobby()->GetRequiredPlayers() == 3;
	} });
	AddCheckMatch(TEXT("round 1 client"), true);
	AddCheckBackInLobby(TEXT("round 1 client"), true);
	Steps.Add({ TEXT("ready again for round 2"), [this]
	{
		if (GetOwnState() && Once())
		{
			GetPlayer()->ServerSetReady(true);
		}
		return GetWorld()->GetGameState<AIVGameState>() != nullptr;
	} });
	AddCheckMatch(TEXT("round 2 client"), true);
	AddCheckBackInLobby(TEXT("round 2 client"), true);
	Steps.Add({ TEXT("host leaves, client lands in the menu"), [this] { return InMenu(); } });
}

void UIVLobbyTest::BuildCodeSteps()
{
	Steps.Add({ TEXT("refuses codes that are not right"), [this]
	{
		if (InMenu() && Once())
		{
			GetSessions().OnSessionEvent.AddUniqueDynamic(this, &UIVLobbyTest::HandleSessionEvent);
			for (const TCHAR* Bad : { TEXT(""), TEXT("1234"), TEXT("127.0.0.1"), TEXT("/Game/IVI/Maps/L_Library?listen"), TEXT("ABCDEFGHJ") })
			{
				JoinFailures = 0;
				GetSessions().JoinByCode(Bad);
				Expect(JoinFailures == 1, FString(TEXT("refused: ")) + Bad);
			}
		}
		return InMenu() && FPlatformTime::Seconds() - StepStartTime > 1.0;
	} });
	Steps.Add({ TEXT("types the room code and joins"), [this]
	{
		FString Code;
		if (InMenu() && FFileHelper::LoadFileToString(Code, *GetCodeFile()) && !Code.IsEmpty() && Once())
		{
			TypeInto(TEXT("Player"), TEXT("CodePlayer"));
			TypeInto(TEXT("Room code"), TEXT(" ") + Code.ToLower() + TEXT(" "));	// 小写和空格也要能用
			Click(TEXT("Join"));
		}
		return GetLobby() && GetPlayer() && GetOwnState();
	} });
	Steps.Add({ TEXT("cannot take an occupied role"), [this]
	{
		if (!GetLobby() || !GetOwnState())
		{
			return false;
		}
		const AIVPlayerState* Teacher = GetLobby()->FindOccupant(EIVTeam::Teacher, EIVStudentRole::None);
		if (!Teacher)
		{
			StepStartTime = FPlatformTime::Seconds();
			return false;
		}
		if (Once())
		{
			GetPlayer()->ServerChooseTeam(EIVTeam::Teacher, EIVStudentRole::None);
		}
		return FPlatformTime::Seconds() - StepStartTime > 1.0 && GetOwnState()->GetTeam() == EIVTeam::None;
	} });
	AddPickRole(TEXT("client picks a free student role"), false);
	AddCheckMatch(TEXT("round 1 client"), false);
	AddCheckBackInLobby(TEXT("round 1 client"), false);
	Steps.Add({ TEXT("leaves the lobby"), [this]
	{
		if (GetLobby() && Once())
		{
			GetSessions().LeaveGame();
		}
		return InMenu();
	} });
	Steps.Add({ TEXT("is refused while a match is running, with a reason"), [this]
	{
		// 等房主开始第二轮后再闯入
		if (InMenu() && FPlatformTime::Seconds() - StepStartTime > 8.0 && Once())
		{
			LastEventDetail.Reset();
			GetSessions().OnSessionEvent.AddUniqueDynamic(this, &UIVLobbyTest::HandleSessionEvent);
			FString Code;
			FFileHelper::LoadFileToString(Code, *GetCodeFile());
			GetSessions().JoinByCode(Code);
		}
		Expect(!GetLobby() && !GetWorld()->GetGameState<AIVGameState>(), TEXT("never enters the running match"));
		return InMenu() && LastEventDetail.Contains(TEXT("already in a match"));
	} });
}

bool UIVLobbyTest::CheckChosenMap()
{
	Expect(GetWorld()->GetName() == FPaths::GetBaseFilename(IVMaps::All[ChosenMap].Path), TEXT("playing on ") + GetWorld()->GetName());
	return true;
}

void UIVLobbyTest::AddPickRole(const FString& Name, bool bTeacher)
{
	Steps.Add({ Name, [this, bTeacher]
	{
		const AIVPlayerState* Own = GetOwnState();
		const AIVLobbyGameState* Lobby = GetLobby();
		// 最后一个人准备后，房主可能立刻开局，这时大厅已经不在了
		if (bActedThisStep && GetWorld()->GetGameState<AIVGameState>())
		{
			return true;
		}
		if (!Own || !Lobby)
		{
			return false;
		}
		if (Own->GetTeam() == EIVTeam::None)
		{
			if (bTeacher)
			{
				GetPlayer()->ServerChooseTeam(EIVTeam::Teacher, EIVStudentRole::None);
			}
			else
			{
				for (const EIVStudentRole StudentRole : { EIVStudentRole::Scholar, EIVStudentRole::Athlete, EIVStudentRole::Monitor })
				{
					if (!Lobby->FindOccupant(EIVTeam::Student, StudentRole))
					{
						GetPlayer()->ServerChooseTeam(EIVTeam::Student, StudentRole);
						break;
					}
				}
			}
		}
		else if (!Own->IsReady() && Once())
		{
			GetPlayer()->ServerSetReady(true);
		}
		return Own->IsReady();
	} });
}

void UIVLobbyTest::AddCheckMatch(const FString& Name, bool bTeacher)
{
	Steps.Add({ Name + TEXT(": match runs with the chosen role and clean state"), [this, bTeacher]
	{
		const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
		const AIVPlayerState* Own = GetOwnState();
		if (!Match || !Own || Match->GetPhase() != EIVMatchPhase::Decoding || !GetPlayer()->GetPawn())
		{
			return false;
		}
		const APawn* Pawn = GetPlayer()->GetPawn();
		Expect(bTeacher ? Pawn->IsA<AIVTeacherCharacter>() : Pawn->IsA<AIVStudentCharacter>(), TEXT("spawned as the chosen role"));
		Expect(bTeacher || Own->GetStudentRole() != EIVStudentRole::None, TEXT("student role survived the map change"));
		Expect(Own->GetStudentState() == EIVStudentState::Healthy && Match->GetEscapedCount() == 0 && Match->GetTerminalsCompleted() == 0
			&& Match->GetResult() == EIVMatchResult::None, TEXT("no data left over from the previous round"));
		bool bDigitsClean = true;
		for (const int32 Digit : Own->GetRevealedDigits())
		{
			bDigitsClean &= Digit == INDEX_NONE;
		}
		Expect(bDigitsClean, TEXT("password starts hidden"));
		Expect(!GetPlayer()->ShouldShowMouseCursor(), TEXT("controls were handed back to the game"));
		return true;
	} });
}

void UIVLobbyTest::AddCheckBackInLobby(const FString& Name, bool bTeacher)
{
	Steps.Add({ Name + TEXT(": returns to the lobby, role kept, not ready"), [this, bTeacher]
	{
		const AIVPlayerState* Own = GetOwnState();
		if (!GetLobby() || !Own || Own->GetTeam() == EIVTeam::None || !GetPlayer()->ShouldShowMouseCursor())
		{
			return false;
		}
		Expect(Own->GetTeam() == (bTeacher ? EIVTeam::Teacher : EIVTeam::Student), TEXT("team kept"));
		Expect(!Own->IsReady(), TEXT("ready flag cleared"));
		return true;
	} });
}

FString UIVLobbyTest::GetCodeFile()
{
	FString File;
	FParse::Value(FCommandLine::Get(), TEXT("IVCodeFile="), File);
	return File;
}

void UIVLobbyTest::CheckRoomCodes()
{
	TSet<FString> Seen;
	for (const TCHAR* Address : { TEXT("192.168.0.1"), TEXT("192.168.255.255"), TEXT("172.16.0.0"), TEXT("172.31.255.254"), TEXT("10.0.0.1"), TEXT("10.255.255.255"), TEXT("26.1.2.3"), TEXT("25.200.1.9"), TEXT("100.64.0.5"), TEXT("100.127.255.255"), TEXT("161.139.20.7"), TEXT("255.255.255.255") })
	{
		for (int32 Port = IVRoomCode::BasePort; Port < IVRoomCode::BasePort + IVRoomCode::PortCount; ++Port)
		{
			const FString Code = IVRoomCode::Encode(Address, Port);
			Expect(IVRoomCode::Decode(IVRoomCode::Format(Code)) == FString::Printf(TEXT("%s:%d"), Address, Port), FString(TEXT("room code round trip for ")) + Address);
			Seen.Add(Code);
		}
	}
	Expect(Seen.Num() == 12 * IVRoomCode::PortCount, TEXT("every room has its own code"));

	// 联机房间号，以及连接用的地址能通过引擎的网址解析
	Expect(FIVOnlineRooms::NormalizeCode(TEXT(" 7k-3oL ")) == TEXT("7K301"), TEXT("online code is cleaned up"));
	Expect(FIVOnlineRooms::NormalizeCode(TEXT("7K39QF")).IsEmpty() && FIVOnlineRooms::NormalizeCode(TEXT("7K3/F")).IsEmpty(), TEXT("other codes are not online codes"));
	const FString Peer = TEXT("EOS:0002aabbccddeeff00112233445566ff");
	const FURL PeerUrl(nullptr, *FString::Printf(TEXT("[%s]"), *Peer), TRAVEL_Absolute);
	Expect(PeerUrl.Valid && PeerUrl.Host == Peer, TEXT("online address survives the engine: ") + PeerUrl.Host);

	// 打错一个字，多数要能当场发现
	const FString Letters(TEXT("0123456789ABCDEFGHJKMNPQRSTVWXYZ"));
	const FString Good = IVRoomCode::Encode(TEXT("192.168.1.23"), IVRoomCode::BasePort);
	int32 Caught = 0;
	int32 Total = 0;
	for (int32 Index = 0; Index < Good.Len(); ++Index)
	{
		for (const TCHAR Letter : Letters)
		{
			FString Typo = Good;
			Typo[Index] = Letter;
			if (Typo != Good)
			{
				++Total;
				Caught += IVRoomCode::Decode(Typo).IsEmpty() ? 1 : 0;
			}
		}
	}
	UE_LOG(LogIV, Display, TEXT("LOBBYTEST ok: %d of %d typos noticed at once"), Caught, Total);
	Expect(Caught * 10 > Total * 6, TEXT("most typos are noticed at once"));
}

void UIVLobbyTest::HandleSessionEvent(EIVSessionEvent Event, const FString& Detail)
{
	JoinFailures += Event == EIVSessionEvent::JoinFailed ? 1 : 0;
	if (Event == EIVSessionEvent::Disconnected)
	{
		LastEventDetail = Detail;
	}
}

void UIVLobbyTest::Expect(bool bCondition, const FString& What)
{
	if (!bCondition)
	{
		UE_LOG(LogIV, Error, TEXT("LOBBYTEST failed: %s [%s]"), *What, *Steps[StepIndex].Name);
		bFailed = true;
	}
}

void UIVLobbyTest::Finish(const FString& Reason)
{
	if (Reason.IsEmpty() && !bFailed)
	{
		UE_LOG(LogIV, Display, TEXT("LOBBYTEST RESULT: PASS (%s)"), *Mode);
	}
	else
	{
		UE_LOG(LogIV, Error, TEXT("LOBBYTEST RESULT: FAIL (%s) %s"), *Mode, *Reason);
	}
	FPlatformMisc::RequestExit(false);
}

bool UIVLobbyTest::Once()
{
	const bool bFirst = !bActedThisStep;
	bActedThisStep = true;
	return bFirst;
}

UIVButton* UIVLobbyTest::FindButton(const FString& Label) const
{
	for (TObjectIterator<UIVButton> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->GetCachedWidget().IsValid() && It->GetIsEnabled() && It->Label && It->Label->GetText().ToString() == Label)
		{
			return *It;
		}
	}
	return nullptr;
}

void UIVLobbyTest::Click(const FString& Label)
{
	UIVButton* Button = FindButton(Label);
	Expect(Button != nullptr, TEXT("no usable button: ") + Label);
	if (Button)
	{
		Button->OnClicked.Broadcast();
	}
}

void UIVLobbyTest::TypeInto(const FString& Hint, const FString& Text)
{
	for (TObjectIterator<UEditableTextBox> It; It; ++It)
	{
		if (It->GetWorld() == GetWorld() && It->GetCachedWidget().IsValid() && It->GetHintText().ToString() == Hint)
		{
			It->SetText(FText::FromString(Text));
			return;
		}
	}
	Expect(false, TEXT("no input box: ") + Hint);
}

void UIVLobbyTest::TakeShot(const TCHAR* Name) const
{
	if (FApp::CanEverRender())
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots") / Name + TEXT(".png"), true, false);
	}
}

bool UIVLobbyTest::InMenu() const
{
	const APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	return Player && Player->GetHUD<AIVMainMenuHUD>();
}

UIVSessionSubsystem& UIVLobbyTest::GetSessions() const
{
	return *GetGameInstance()->GetSubsystem<UIVSessionSubsystem>();
}

AIVPlayerController* UIVLobbyTest::GetPlayer() const
{
	return Cast<AIVPlayerController>(GetGameInstance()->GetFirstLocalPlayerController());
}

AIVPlayerState* UIVLobbyTest::GetOwnState() const
{
	const AIVPlayerController* Player = GetPlayer();
	return Player ? Player->GetPlayerState<AIVPlayerState>() : nullptr;
}

AIVLobbyGameState* UIVLobbyTest::GetLobby() const
{
	return GetWorld()->GetGameState<AIVLobbyGameState>();
}
