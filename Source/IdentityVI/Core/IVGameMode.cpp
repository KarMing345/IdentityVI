#include "Core/IVGameMode.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVMaps.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Dev/IVEditorPlay.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVProps.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "TimerManager.h"
#include "UI/IVMatchHUD.h"

AIVGameMode::AIVGameMode()
{
	bUseSeamlessTravel = true;
	GameStateClass = AIVGameState::StaticClass();
	PlayerStateClass = AIVPlayerState::StaticClass();
	PlayerControllerClass = AIVPlayerController::StaticClass();
	HUDClass = AIVMatchHUD::StaticClass();
	TeacherClass = AIVTeacherCharacter::StaticClass();
	StudentClass = AIVStudentCharacter::StaticClass();
}

void AIVGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	// 由大厅的人数设置传入；直接打开地图测试时也可以手动加
	RequiredPlayers = FMath::Max(1, UGameplayStatics::GetIntOption(Options, TEXT("DevPlayers"), RequiredPlayers));
	bFromLobby = UGameplayStatics::HasOption(Options, TEXT("FromLobby"));
	MapIndex = UGameplayStatics::GetIntOption(Options, IVMaps::Option, IVMaps::Default);
	if (!bFromLobby)
	{
		if (const int32 Players = IVEditorPlay::PlayerCount(GetWorld()))
		{
			RequiredPlayers = Players;
		}
	}
}

void AIVGameMode::HandleMatchIsWaitingToStart()
{
	Super::HandleMatchIsWaitingToStart();
	if (bFromLobby)
	{
		// 有人在加载途中掉线时人数永远凑不齐，不能让其他人一直等
		constexpr float WaitSeconds = 60.f;
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &AIVGameMode::HandleWaitTimeout, WaitSeconds, false);
	}
}

void AIVGameMode::HandleWaitTimeout()
{
	if (!HasMatchStarted())
	{
		UE_LOG(LogIV, Warning, TEXT("Only %d of %d players loaded in time; returning to the lobby."), NumPlayers, RequiredPlayers);
		ReturnToLobby();
	}
}

void AIVGameMode::InitGameState()
{
	Super::InitGameState();
	GetIVGameState()->SetMatchConfig(MatchConfig);
}

void AIVGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && (HasMatchStarted() || GetNumPlayers() >= RequiredPlayers))
	{
		ErrorMessage = TEXT("MatchInProgress");
	}
}

bool AIVGameMode::ReadyToStartMatch_Implementation()
{
	// NumPlayers 不含还在加载地图的玩家，所以会自然等到全员进场
	return GetMatchState() == MatchState::WaitingToStart && NumPlayers >= RequiredPlayers;
}

void AIVGameMode::HandleMatchHasStarted()
{
	// 必须先定好阵营，Super 会为每个玩家生成角色
	AssignMissingTeams();
	GeneratePassword();
	SelectTerminals();
	UsedPlayerStarts.Reset();	// 登录时引擎已替每人选过一次（那时还没分阵营），不能算数

	GetIVGameState()->StartIntro();
	GetIVGameState()->SetPhase(EIVMatchPhase::Preparing);

	Super::HandleMatchHasStarted();

	// 每个人看完自己的开场镜头才能动；学生的短，所以会先跑
	for (AIVCharacterBase* Character : TActorRange<AIVCharacterBase>(GetWorld()))
	{
		Character->ApplySpeedModifier(0.f, Character->GetIntroSeconds());
	}
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AIVGameMode::BeginDecoding, UIVMatchConfig::Get(this).StudentIntroSeconds, false);
}

void AIVGameMode::BeginDecoding()
{
	const float MatchSeconds = UIVMatchConfig::Get(this).MatchSeconds;
	AIVGameState* State = GetIVGameState();
	if (State->GetPhase() != EIVMatchPhase::Preparing)
	{
		return;
	}
	State->SetMatchEndTime(State->GetServerWorldTimeSeconds() + MatchSeconds);
	State->SetPhase(EIVMatchPhase::Decoding);
	GetWorldTimerManager().SetTimer(MatchTimer, this, &AIVGameMode::HandleTimeUp, MatchSeconds, false);
	GetWorldTimerManager().SetTimer(VentTimer, this, &AIVGameMode::UpdateVents, 0.5f, true);
}

void AIVGameMode::AssignMissingTeams()
{
	// 正常流程由大厅选好；直接打开地图测试时在这里补上
	bool bHasTeacher = false;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		bHasTeacher |= State && State->GetTeam() == EIVTeam::Teacher;
	}
	for (APlayerState* Player : GameState->PlayerArray)
	{
		AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (State && State->GetTeam() == EIVTeam::None)
		{
			State->SetTeamAndRole(bHasTeacher ? EIVTeam::Student : EIVTeam::Teacher, EIVStudentRole::None);
			bHasTeacher = true;
		}
		if (State && State->GetTeam() == EIVTeam::Student && State->GetStudentRole() == EIVStudentRole::None)
		{
			for (const EIVStudentRole FreeRole : { EIVStudentRole::Scholar, EIVStudentRole::Athlete, EIVStudentRole::Monitor })
			{
				const bool bTaken = GameState->PlayerArray.ContainsByPredicate([FreeRole](const APlayerState* Other)
				{
					const AIVPlayerState* OtherState = Cast<AIVPlayerState>(Other);
					return OtherState && OtherState->GetStudentRole() == FreeRole;
				});
				if (!bTaken)
				{
					State->SetTeamAndRole(EIVTeam::Student, FreeRole);
					break;
				}
			}
		}
	}
}

void AIVGameMode::GeneratePassword()
{
	const int32 Length = UIVMatchConfig::Get(this).TerminalsNeeded;
	Password.Reset(Length);
	for (int32 Index = 0; Index < Length; ++Index)
	{
		Password.Add(FMath::RandRange(0, 9));
	}
	for (APlayerState* Player : GameState->PlayerArray)
	{
		AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (State && State->GetTeam() == EIVTeam::Student)
		{
			State->InitDigits(Length);
		}
	}
}

void AIVGameMode::SelectTerminals()
{
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	TArray<AIVComputerTerminal*> Candidates;
	for (AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		Terminal->SetEnabledForMatch(false);
		Candidates.Add(Terminal);
	}

	// 反复洗牌并贪心挑选；一次可能挑不满，所以多试几次，保留最好的结果
	constexpr int32 MaxAttempts = 100;
	const double MinDistanceSquared = FMath::Square(static_cast<double>(Config.TerminalMinDistance));
	TArray<AIVComputerTerminal*> Best;
	for (int32 Attempt = 0; Attempt < MaxAttempts && Best.Num() < Config.TerminalCount; ++Attempt)
	{
		for (int32 Index = Candidates.Num() - 1; Index > 0; --Index)
		{
			Candidates.Swap(Index, FMath::RandRange(0, Index));
		}
		TArray<AIVComputerTerminal*> Picked;
		for (AIVComputerTerminal* Candidate : Candidates)
		{
			const bool bFarEnough = !Picked.ContainsByPredicate([&](const AIVComputerTerminal* Other)
			{
				return FVector::DistSquared(Candidate->GetActorLocation(), Other->GetActorLocation()) < MinDistanceSquared;
			});
			if (bFarEnough && Picked.Num() < Config.TerminalCount)
			{
				Picked.Add(Candidate);
			}
		}
		if (Picked.Num() > Best.Num())
		{
			Best = MoveTemp(Picked);
		}
	}

	if (Best.Num() < Config.TerminalCount)
	{
		UE_LOG(LogIV, Error, TEXT("Only %d of %d terminals could be placed at least %.0f cm apart. Add or spread out terminals in the map."),
			Best.Num(), Config.TerminalCount, Config.TerminalMinDistance);
	}

	ActiveTerminals.Reset();
	for (AIVComputerTerminal* Terminal : Best)
	{
		Terminal->SetEnabledForMatch(true);
		ActiveTerminals.Add(Terminal);
	}
}

UClass* AIVGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const AIVPlayerState* State = InController ? InController->GetPlayerState<AIVPlayerState>() : nullptr;
	if (State && State->GetTeam() == EIVTeam::Teacher)
	{
		return TeacherClass;
	}
	return StudentClass;
}

AActor* AIVGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// 地图里的 PlayerStart 用 PlayerStartTag 区分："Teacher" 或 "Student"
	const AIVPlayerState* State = Player ? Player->GetPlayerState<AIVPlayerState>() : nullptr;
	const FName WantedTag = State && State->GetTeam() == EIVTeam::Teacher ? FName(TEXT("Teacher")) : FName(TEXT("Student"));

	TArray<APlayerStart*> Free;
	for (APlayerStart* Start : TActorRange<APlayerStart>(GetWorld()))
	{
		if (Start->PlayerStartTag == WantedTag && !UsedPlayerStarts.Contains(Start))
		{
			Free.Add(Start);
		}
	}
	if (Free.IsEmpty())
	{
		return Super::ChoosePlayerStart_Implementation(Player);
	}
	APlayerStart* Chosen = Free[FMath::RandRange(0, Free.Num() - 1)];
	UsedPlayerStarts.Add(Chosen);
	return Chosen;
}

void AIVGameMode::HandleTerminalCompleted(const AIVComputerTerminal* Terminal, const TArray<AIVPlayerState*>& Contributors)
{
	// 修好哪台都一样，每次给出下一位
	AIVGameState* State = GetIVGameState();
	const int32 Index = State->GetTerminalsCompleted();
	if (!Password.IsValidIndex(Index))
	{
		return;
	}
	for (APlayerState* Player : GameState->PlayerArray)
	{
		AIVPlayerState* Student = Cast<AIVPlayerState>(Player);
		if (Student && Student->GetTeam() == EIVTeam::Student)
		{
			Student->RevealDigit(Index, Password[Index]);
		}
	}
	for (AIVPlayerState* Contributor : Contributors)
	{
		++Contributor->EditStats().TerminalsCompleted;
	}

	State->AddCompletedTerminal();
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	if (State->GetTerminalsCompleted() >= Config.TerminalsNeeded)
	{
		for (AIVComputerTerminal* Other : ActiveTerminals)
		{
			Other->SwitchOff();	// 已经修好的不受影响
		}
	}
	if (State->GetTerminalsCompleted() >= Config.VentMinTerminals)
	{
		for (AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
		{
			Vent->Appear();
		}
	}
	if (State->GetPhase() == EIVMatchPhase::Decoding && State->GetTerminalsCompleted() >= Config.MinDigitsToAttempt)
	{
		State->SetBellEndTime(State->GetServerWorldTimeSeconds() + Config.BellSeconds);
		State->SetPhase(EIVMatchPhase::ExitPowered);
	}
}

bool AIVGameMode::IsPasswordDigitCorrect(int32 Index, int32 Digit) const
{
	return Password.IsValidIndex(Index) && Password[Index] == Digit;
}

void AIVGameMode::HandleStudentStateChanged(AIVStudentCharacter* Student, EIVStudentState NewState)
{
	if (AIVPlayerState* State = Student->GetPlayerState<AIVPlayerState>())
	{
		State->SetStudentState(NewState);
	}
	if (NewState == EIVStudentState::Escaped)
	{
		GetIVGameState()->AddEscaped();
	}
	CheckEndConditions();
}

void AIVGameMode::CheckEndConditions(const APlayerState* Leaving)
{
	AIVGameState* State = GetIVGameState();
	if (bEliminatingRemaining || !HasMatchStarted() || State->GetPhase() == EIVMatchPhase::Finished)
	{
		return;
	}

	if (State->GetPhase() == EIVMatchPhase::Closing)
	{
		// 最后的镜头正在播；主角掉线就直接结算
		const AIVStudentCharacter* Star = State->GetFinisher().Student;
		if (Leaving && (!Star || Star->GetPlayerState() == Leaving))
		{
			FinishMatch(CalculateResult(State->GetEscapedCount()));
		}
		return;
	}

	int32 Remaining = 0;
	int32 Active = 0;
	for (const APlayerState* Player : State->PlayerArray)
	{
		const AIVPlayerState* Student = Cast<AIVPlayerState>(Player);
		if (Student && Student != Leaving && Student->GetTeam() == EIVTeam::Student)
		{
			Remaining += !IV::IsFinalState(Student->GetStudentState());
			Active += IV::IsActiveState(Student->GetStudentState());
		}
	}

	if (Active == 0)
	{
		// 没有人能救人了
		if (Remaining > 0 && BeginLastStand(Leaving))
		{
			return;
		}
		if (Remaining > 0)
		{
			// 剩下的人都在椅子上：看完他们晕倒才结算
			EliminateRemainingStudents();
			BeginClosing();
			GetWorldTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this] { FinishMatch(CalculateResult(GetIVGameState()->GetEscapedCount())); }),
				UIVMatchConfig::Get(this).ChairCollapseSeconds, false);
			return;
		}
		FinishMatch(CalculateResult(State->GetEscapedCount()));
	}
}

bool AIVGameMode::IsLastStudent(const AIVStudentCharacter& Student) const
{
	return GetIVGameState()->GetLastStudent() == &Student;
}

bool AIVGameMode::BeginLastStand(const APlayerState* Leaving)
{
	AIVGameState* State = GetIVGameState();
	AIVStudentCharacter* Last = nullptr;
	AIVStudentCharacter* Carried = nullptr;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		if (!Student->GetPlayerState() || Student->GetPlayerState() == Leaving)
		{
			continue;
		}
		const UIVStudentStatusComponent* Status = Student->GetStatus();
		if (Status->GetState() == EIVStudentState::Downed && (!Last || Status->GetDownedTime() > Last->GetStatus()->GetDownedTime()))
		{
			Last = Student;
		}
		Carried = Status->GetState() == EIVStudentState::Carried ? Student : Carried;
	}
	if (!GetTeacher() || (!Last && !Carried))
	{
		return false;
	}
	if (!Last)
	{
		// 最后的队友走了，老师正抱着他：放回地上。这会再走一次这里
		Carried->GetStatus()->TrySetState(EIVStudentState::Downed);
		return true;
	}
	if (State->GetLastStudent() != Last)
	{
		UE_LOG(LogIV, Log, TEXT("Last student: %s"), *Last->GetName());
		State->SetLastStudent(Last);
		Last->bAlwaysRelevant = true;
	}
	EliminateRemainingStudents(Last);
	return true;
}

void AIVGameMode::BeginClosing()
{
	GetWorldTimerManager().ClearTimer(MatchTimer);
	GetWorldTimerManager().ClearTimer(VentTimer);
	GetIVGameState()->SetPhase(EIVMatchPhase::Closing);
}

void AIVGameMode::StartFinisher(AIVTeacherCharacter& Teacher, AIVStudentCharacter& Student)
{
	AIVGameState* State = GetIVGameState();
	if (!State->IsPlayPhase() || !IsLastStudent(Student) || Student.GetStatus()->GetState() != EIVStudentState::Downed)
	{
		return;
	}
	Teacher.UnCrouch();
	Student.UnCrouch();

	// 从老师现在的方向开始，找一个两人之间没有东西、镜头也有空间的方向
	constexpr double Gap = 105.0;	// 和 moves.py 一致，尺才打得到
	const FVector Center = Student.GetActorLocation();
	const double Toward = (Teacher.GetActorLocation() - Center).Rotation().Yaw;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IVFinisher), false, &Teacher);
	Params.AddIgnoredActor(&Student);
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	const auto Room = [&](const FVector& From, const FVector& Way, double Length, float Radius)
	{
		FHitResult Hit;
		return GetWorld()->SweepSingleByObjectType(Hit, From, From + Way * Length, FQuat::Identity, Solid, FCollisionShape::MakeSphere(Radius), Params) ? static_cast<double>(Hit.Distance) : Length;
	};
	double Best = -1.0;
	double BestYaw = Toward;
	for (int32 Index = 0; Index < 24; ++Index)
	{
		const double Off = (Index + 1) / 2 * 15.0 * (Index % 2 ? 1.0 : -1.0);
		const FVector Way = FRotator(0.0, Toward + Off, 0.0).Vector();
		const FVector Side = FVector::CrossProduct(Way, FVector::UpVector);		// 学生的左边：大部分镜头在这一侧
		const double Free = Room(Center, Way, Gap + 30.0, 30.f);
		if (Free < Gap)
		{
			continue;
		}
		const double Score = Free + Room(Center + Way * 50.0, Side, 265.0, 15.f) * 1.5 + Room(Center, -Way, 170.0, 15.f) + Room(Center + Way * 50.0, -Side, 125.0, 15.f) - FMath::Abs(Off) * 0.4;
		if (Score > Best)
		{
			Best = Score;
			BestYaw = Toward + Off;
		}
	}

	FIVFinisher Finisher;
	Finisher.Teacher = &Teacher;
	Finisher.Student = &Student;
	Finisher.StudentPlace = Center;
	Finisher.TeacherPlace = Center + FRotator(0.0, BestYaw, 0.0).Vector() * Gap;
	Finisher.TeacherPlace.Z = Teacher.GetActorLocation().Z;
	Finisher.Floor = static_cast<float>(Center.Z - Student.GetSimpleCollisionHalfHeight());
	Finisher.StartServerTime = State->GetServerWorldTimeSeconds();
	BeginClosing();
	State->StartFinisher(Finisher);
	UE_LOG(LogIV, Log, TEXT("Finisher: %s and %s"), *Teacher.GetName(), *Student.GetName());

	Teacher.GetInteraction()->StopInteraction();
	Teacher.bAlwaysRelevant = true;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* Player = It->Get())
		{
			Player->SetViewTarget(&Teacher);	// 画面由 AIVCameraManager 决定；这样每个人都收得到这里的角色
		}
	}
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AIVGameMode::CompleteFinisher, UIVMatchConfig::Get(this).FinisherSeconds, false);
}

void AIVGameMode::CompleteFinisher()
{
	EliminateRemainingStudents();
	FinishMatch(CalculateResult(GetIVGameState()->GetEscapedCount()));
}

void AIVGameMode::HandleVentClosed()
{
	NextVentTime = GetWorld()->GetTimeSeconds() + UIVMatchConfig::Get(this).VentReopenSeconds;
}

void AIVGameMode::UpdateVents()
{
	const AIVGameState* State = GetIVGameState();
	if (!State->IsPlayPhase() || State->GetTerminalsCompleted() < UIVMatchConfig::Get(this).VentMinTerminals || GetWorld()->GetTimeSeconds() < NextVentTime)
	{
		return;
	}
	int32 Remaining = 0;
	for (const APlayerState* Player : State->PlayerArray)
	{
		const AIVPlayerState* Student = Cast<AIVPlayerState>(Player);
		Remaining += Student && Student->GetTeam() == EIVTeam::Student && !IV::IsFinalState(Student->GetStudentState());
	}
	if (Remaining != 1)
	{
		return;
	}

	TArray<AIVVent*> Choices;
	for (AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
	{
		if (Vent->IsOpen())
		{
			return;	// 同时只开一个
		}
		if (Vent != LastVent)
		{
			Choices.Add(Vent);
		}
	}
	if (!Choices.IsEmpty())
	{
		LastVent = Choices[FMath::RandRange(0, Choices.Num() - 1)];
		LastVent->SetOpen(true);
	}
}

void AIVGameMode::EliminateRemainingStudents(const AIVStudentCharacter* Except)
{
	TGuardValue<bool> Guard(bEliminatingRemaining, true);
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		if (Student != Except)
		{
			Student->GetStatus()->TrySetState(EIVStudentState::Eliminated);
		}
	}
}

void AIVGameMode::HandleTimeUp()
{
	EliminateRemainingStudents();
	FinishMatch(CalculateResult(GetIVGameState()->GetEscapedCount()));
}

EIVMatchResult AIVGameMode::CalculateResult(int32 EscapedCount)
{
	switch (EscapedCount)
	{
	case 0: return EIVMatchResult::TeacherPerfect;
	case 1: return EIVMatchResult::TeacherWin;
	case 2: return EIVMatchResult::StudentWin;
	default: return EIVMatchResult::StudentPerfect;
	}
}

void AIVGameMode::FinishMatch(EIVMatchResult Result)
{
	AIVGameState* State = GetIVGameState();
	if (State->GetPhase() == EIVMatchPhase::Finished)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(MatchTimer);
	GetWorldTimerManager().ClearTimer(VentTimer);
	GetWorldTimerManager().ClearTimer(PhaseTimer);
	State->SetResult(Result);
	State->SetPhase(EIVMatchPhase::Finished);
	EndMatch();
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &AIVGameMode::ReturnToLobby, UIVMatchConfig::Get(this).ResultSeconds, false);
}

void AIVGameMode::ReturnToLobby()
{
	if (FPackageName::DoesPackageExist(LobbyMapPath))
	{
		GetWorld()->ServerTravel(FString::Printf(TEXT("%s?listen?DevPlayers=%d?%s=%d"), *LobbyMapPath, RequiredPlayers, IVMaps::Option, MapIndex));
	}
	else
	{
		UE_LOG(LogIV, Warning, TEXT("Lobby map %s does not exist yet; restarting the current map."), *LobbyMapPath);
		RestartGame();
	}
}

void AIVGameMode::Logout(AController* Exiting)
{
	const AIVPlayerState* State = Exiting ? Exiting->GetPlayerState<AIVPlayerState>() : nullptr;
	if (State && HasMatchStarted() && !GetWorld()->bIsTearingDown)
	{
		if (State->GetTeam() == EIVTeam::Teacher)
		{
			FinishMatch(EIVMatchResult::Aborted);
		}
		else
		{
			CheckEndConditions(State);
		}
	}
	Super::Logout(Exiting);
}

AIVTeacherCharacter* AIVGameMode::GetTeacher() const
{
	TActorIterator<AIVTeacherCharacter> It(GetWorld());
	return It ? *It : nullptr;
}

void AIVGameMode::RevealToTeacher(const FVector& Location, float Seconds, EIVRevealReason Reason, AIVStudentCharacter* Who) const
{
	const AIVTeacherCharacter* Teacher = GetTeacher();
	if (AIVPlayerController* Controller = Teacher ? Teacher->GetController<AIVPlayerController>() : nullptr)
	{
		Controller->ClientRevealLocation(Location, Seconds, Reason, Who);
	}
}

AIVGameState* AIVGameMode::GetIVGameState() const
{
	return GetGameState<AIVGameState>();
}
