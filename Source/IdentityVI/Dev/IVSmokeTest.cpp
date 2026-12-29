#include "Dev/IVSmokeTest.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Characters/IVFootprints.h"
#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/MeshComponent.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"
#include "Interactables/IVProps.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	constexpr double StepTimeout = 20.0;

	FString DigitsToString(const TArray<int32>& Digits)
	{
		return FString::JoinBy(Digits, TEXT(","), [](int32 Digit) { return FString::FromInt(Digit); });
	}
}

bool UIVSmokeTest::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("IVSmoke"));
#endif
}

void UIVSmokeTest::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	AIVGameState* Match = World->GetGameState<AIVGameState>();
	AIVPlayerController* Player = Cast<AIVPlayerController>(World->GetFirstPlayerController());
	if (!Match || !Player)
	{
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (ExitTime > 0.0)
	{
		if (!bResultShot && Now > ExitTime - 2.0)
		{
			bResultShot = true;
			Shot(TEXT("99_result"));
		}
		if (Now > ExitTime)
		{
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	TickCloseUp();
	TickScenes(*Match);
	CheckFacing();
	bMechanics = FParse::Param(FCommandLine::Get(), TEXT("IVMechanics"));
	if (!bConfigApplied)
	{
		ApplyFastConfig(*Match);
		bConfigApplied = true;
	}
	if (World->GetNetMode() != NM_Client)
	{
		TickServer(*Match);
	}
	if (bMechanics)
	{
		TickOrders(*Player);
	}
	else if (Now >= NextAutopilotTime)
	{
		NextAutopilotTime = Now + 0.25;
		TickAutopilot(*Player);
	}
	// 坐上椅子一秒后自己看到的画面
	const AIVStudentCharacter* OwnStudent = Player->GetPawn<AIVStudentCharacter>();
	if (!OwnStudent || OwnStudent->GetStatus()->GetState() != EIVStudentState::Detained)
	{
		SeatedTime = Now;
	}
	else if (!bSeatedShot && Now - SeatedTime > 0.5)
	{
		bSeatedShot = true;
		Shot(TEXT("seated_view"));
	}
	if (Match->GetPhase() == EIVMatchPhase::Finished && !bSummaryLogged)
	{
		bSummaryLogged = true;
		LogLocalSummary(*Match, *Player);
		if (World->GetNetMode() == NM_Client)
		{
			ExitTime = Now + 1.0;
		}
	}
}

void UIVSmokeTest::ApplyFastConfig(const AIVGameState& Match) const
{
	// 只改本进程内存里的数值，让整局在一分钟内跑完
	UIVMatchConfig& Config = const_cast<UIVMatchConfig&>(UIVMatchConfig::Get(&Match));
	if (!FParse::Param(FCommandLine::Get(), TEXT("IVCloseUp")))	// 拍动作时看完整的开场
	{
		Config.StudentIntroSeconds = 1.5f;
		Config.TeacherIntroSeconds = 2.5f;
	}
	Config.DecodeSeconds = 2.f;
	Config.SecondsPerDigit = 0.4f;
	Config.WrongDigitLockSeconds = 1.f;
	Config.HealSeconds = 1.f;
	Config.AttackHitRecovery = 0.5f;
	Config.AttackMissRecovery = 0.5f;
	if (bMechanics)
	{
		Config.DecodeSeconds = 60.f;
		Config.CalibrationMinInterval = 1.f;
		Config.CalibrationMaxInterval = 1.2f;
		Config.NoiseRunPerSecond = 50.f;
		Config.SelfRecoverSeconds = 2.f;
		Config.VentReopenSeconds = 2.f;
	}
}

void UIVSmokeTest::TickAutopilot(AIVPlayerController& Player)
{
	AIVCharacterBase* Character = Player.GetPawn<AIVCharacterBase>();
	if (!Character || !Character->CanAct())
	{
		return;
	}

	AIVTeacherCharacter* OwnTeacher = Cast<AIVTeacherCharacter>(Character);
	if (OwnTeacher && OwnTeacher->HasAuthority() && OwnTeacher->GetCarriedStudent() && FParse::Param(FCommandLine::Get(), TEXT("IVCloseUp")))
	{
		if (CloseUpCarrySeconds < 1.8f)
		{
			return;	// TickCloseUp 正在让老师扛着学生跑
		}
	}
	if (OwnTeacher && !OwnTeacher->GetCarriedStudent())
	{
		for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
		{
			if (Student->GetStatus()->IsActive() && Student->GetDistanceTo(OwnTeacher) < 200.f)
			{
				OwnTeacher->RequestAttack();
				return;
			}
		}
	}

	const bool bUseCarts = FParse::Param(FCommandLine::Get(), TEXT("IVTeacherWins"));
	UIVInteractionComponent* Interaction = Character->GetInteraction();
	const UIVInteractableComponent* Active = Interaction->GetActiveTarget();
	if (!Active)
	{
		const UIVInteractableComponent* Best = Interaction->FindBestTarget();
		const AActor* Target = Best ? Best->GetOwner() : nullptr;
		if (Target && (Target->IsA<AIVStudentCharacter>() || Target->IsA<AIVDetentionChair>() || Target->IsA<AIVComputerTerminal>() || Target->IsA<AIVExitDoor>() || (Target->IsA<AIVBookCart>() && bUseCarts)))
		{
			Interaction->RequestStart();
		}
		return;
	}

	const AIVExitDoor* ActiveDoor = Cast<AIVExitDoor>(Active->GetOwner());
	const AIVPlayerState* State = Player.GetPlayerState<AIVPlayerState>();
	const int32 Index = ActiveDoor ? ActiveDoor->GetCorrectDigits() : INDEX_NONE;
	const double Now = GetWorld()->GetTimeSeconds();
	if (State && State->GetRevealedDigits().IsValidIndex(Index) && (Index != LastDigitIndex || Now - LastDigitTime > 1.5))
	{
		int32 Digit = State->GetRevealedDigits()[Index];
		if (!bTriedWrongDigit)
		{
			bTriedWrongDigit = true;
			Digit = (Digit + 1) % 10;	// 先故意输错一次，检查锁定
		}
		LastDigitIndex = Index;
		LastDigitTime = Now;
		Interaction->ServerSubmitDigit(static_cast<uint8>(Digit));
	}
}

void UIVSmokeTest::AssignTestTeams(AIVGameState& Match) const
{
	if (!FParse::Param(FCommandLine::Get(), TEXT("IVClientTeacher")))
	{
		return;	// 默认规则：第一名玩家（主机）当老师
	}
	for (int32 Index = 0; Index < Match.PlayerArray.Num() && Index < 2; ++Index)
	{
		AIVPlayerState* State = Cast<AIVPlayerState>(Match.PlayerArray[Index]);
		if (State && State->GetTeam() == EIVTeam::None)
		{
			State->SetTeamAndRole(Index == 0 ? EIVTeam::Student : EIVTeam::Teacher, EIVStudentRole::None);
		}
	}
}

void UIVSmokeTest::TickServer(AIVGameState& Match)
{
	if (bFinished)
	{
		return;
	}
	if (Match.GetPhase() == EIVMatchPhase::WaitingForPlayers)
	{
		AssignTestTeams(Match);
	}


	const double Now = GetWorld()->GetTimeSeconds();
	if (StepIndex == INDEX_NONE)
	{
		if (Match.GetPhase() == EIVMatchPhase::Decoding)
		{
			CheckSetup();
			if (bFailed)
			{
				Finish(TEXT("setup"));
				return;
			}
			if (bMechanics)
			{
				BuildMechanicsSteps();
			}
			else
			{
				FParse::Param(FCommandLine::Get(), TEXT("IVTeacherWins")) ? BuildTeacherWinSteps() : BuildSteps();
			}
			if (bFailed)
			{
				Finish(TEXT("scenario setup"));
				return;
			}
			// 学生先能动，老师要等自己的开场播完
			Expect(!Teacher->CanAct(), TEXT("the teacher is still in the opening scene"));
			Steps.Insert({ TEXT("the teacher can move after the opening scene"), [] {}, [this] { return Teacher->CanAct() && !Teacher->IsInIntro(); } }, 0);
			Steps.Insert({ TEXT("students can move before the teacher"), [] {},
				[this] { return !Teacher->CanAct() && !Students.ContainsByPredicate([](const AIVStudentCharacter* Student) { return !Student->CanAct(); }); } }, 0);
			StepIndex = 0;
			StepStartTime = Now;
			Steps[0].Enter();
		}
		else if (Now > 260.0)	// 四个进程一起启动，内存不够时很慢
		{
			Finish(TEXT("players did not join in time"));
		}
		return;
	}

	if (Steps[StepIndex].IsDone())
	{
		UE_LOG(LogIV, Display, TEXT("SMOKE ok: %s (%.1fs)"), *Steps[StepIndex].Name, Now - StepStartTime);
		Shot(FString::Printf(TEXT("%02d_%s"), StepIndex, *Steps[StepIndex].Name.Replace(TEXT(" "), TEXT("_")).Replace(TEXT(","), TEXT(""))));
		if (++StepIndex == Steps.Num())
		{
			Finish(FString());
			return;
		}
		StepStartTime = Now;
		Steps[StepIndex].Enter();
	}
	else if (Now - StepStartTime > StepTimeout)
	{
		Finish(TEXT("timeout in step: ") + Steps[StepIndex].Name);
	}
}

void UIVSmokeTest::CheckSetup()
{
	TActorIterator<AIVTeacherCharacter> TeacherIt(GetWorld());
	Teacher = TeacherIt ? *TeacherIt : nullptr;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		Students.Add(Student);
	}
	for (AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		if (Terminal->IsEnabledForMatch())
		{
			Terminals.Add(Terminal);
		}
	}
	TActorIterator<AIVDetentionChair> ChairIt(GetWorld());
	Chair = ChairIt ? *ChairIt : nullptr;
	TActorIterator<AIVExitDoor> DoorIt(GetWorld());
	Door = DoorIt ? *DoorIt : nullptr;

	Expect(Teacher != nullptr, TEXT("one teacher spawned"));
	int32 WantedStudents = 2;
	FParse::Value(FCommandLine::Get(), TEXT("IVStudents="), WantedStudents);
	Expect(Students.Num() == WantedStudents, FString::Printf(TEXT("%d students spawned"), WantedStudents));
	Expect(Chair && Door, TEXT("map has a chair and a door"));
	Expect(Terminals.Num() == 6, TEXT("six terminals enabled"));
	for (int32 A = 0; A < Terminals.Num(); ++A)
	{
		for (int32 B = A + 1; B < Terminals.Num(); ++B)
		{
			Expect(Terminals[A]->GetDistanceTo(Terminals[B]) >= 1400.f, FString::Printf(TEXT("terminals %d and %d are 14 m apart"), A, B));
		}
	}
	for (int32 A = 0; A < Students.Num(); ++A)
	{
		Expect(!Teacher || Students[A]->GetDistanceTo(Teacher) > 1000.f, FString::Printf(TEXT("student %d starts away from the teacher"), A + 1));
		for (int32 B = A + 1; B < Students.Num(); ++B)
		{
			Expect(Students[A]->GetDistanceTo(Students[B]) > 1000.f, FString::Printf(TEXT("students %d and %d start apart"), A + 1, B + 1));
		}
	}
	if (Teacher)
	{
		Expect(Teacher->GetPlayerState<AIVPlayerState>()->GetRevealedDigits().IsEmpty(), TEXT("teacher has no password data"));
		Expect((Teacher->GetController() == GetWorld()->GetFirstPlayerController()) != FParse::Param(FCommandLine::Get(), TEXT("IVClientTeacher")),
			TEXT("teacher is played by the requested process"));
	}
}

void UIVSmokeTest::BuildSteps()
{
	AIVStudentCharacter* A = Students[0];
	AIVStudentCharacter* B = Students[1];
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const FVector TeacherHome = Teacher->GetActorLocation();
	const FVector FarFromChair = B->GetActorLocation();
	const auto StateOf = [](const AIVStudentCharacter* Student) { return Student->GetStatus()->GetState(); };

	Steps.Add({ TEXT("teacher hits a student"),
		[=, this] { PlaceNear(Teacher, A->GetActorLocation(), 120.0); },
		[=] { return StateOf(A) != EIVStudentState::Healthy; } });
	Steps.Add({ TEXT("second hit downs, teacher picks up"),
		[=, this] { PlaceNear(Teacher, A->GetActorLocation(), 120.0); },
		[=, this] { return StateOf(A) == EIVStudentState::Carried && Teacher->GetCarriedStudent() == A; } });
	Steps.Add({ TEXT("teacher seats student on chair"),
		[=, this] { PlaceNear(Teacher, Chair->GetActorLocation(), 130.0); },
		[=, this] { return StateOf(A) == EIVStudentState::Detained && Chair->GetOccupant() == A && !Teacher->GetCarriedStudent(); } });
	Steps.Add({ TEXT("teammate rescues"),
		[=, this]
		{
			Teacher->TeleportTo(FVector::DistSquared(TeacherHome, Chair->GetActorLocation()) > 1.0e6 ? TeacherHome : FarFromChair, Teacher->GetActorRotation());
			PlaceNear(B, Chair->GetActorLocation(), 130.0);
			B->SetActorRotation(B->GetActorRotation() + FRotator(0.0, 180.0, 0.0));	// 故意背对着，应该自己转过来
		},
		[=, this] { return IV::IsActiveState(StateOf(A)) && !Chair->GetOccupant(); } });
	Steps.Add({ TEXT("teammate heals"),
		[=, this]
		{
			PlaceNear(B, A->GetActorLocation(), 110.0);
			B->SetActorRotation(B->GetActorRotation() + FRotator(0.0, 180.0, 0.0));
		},
		[=] { return StateOf(A) == EIVStudentState::Healthy; } });

	const int32 Needed = UIVMatchConfig::Get(this).TerminalsNeeded;
	for (int32 Index = 0; Index < Needed; ++Index)
	{
		AIVComputerTerminal* Terminal = Terminals[Index];
		Steps.Add({ FString::Printf(TEXT("decode terminal %d"), Index + 1),
			[=, this]
			{
				// 老师的位置固定，电脑可能就在旁边，先把老师移到最远的椅子
				AIVDetentionChair* Farthest = Chair;
				for (AIVDetentionChair* Other : TActorRange<AIVDetentionChair>(GetWorld()))
				{
					if (Other->GetDistanceTo(Terminal) > Farthest->GetDistanceTo(Terminal))
					{
						Farthest = Other;
					}
				}
				PlaceNear(Teacher, Farthest->GetActorLocation(), 130.0);
				PlaceNear(A, Terminal->GetActorLocation(), 130.0);
				PlaceNear(B, Terminal->GetActorLocation(), 130.0);
				if (Index == Needed - 1 && Students.Num() > 2)
				{
					PlaceNear(Students[2], Terminals[Needed]->GetActorLocation(), 130.0);	// 一个人慢，会修到一半被关掉
				}
			},
			[=] { return Terminal->IsCompleted() && Match->GetTerminalsCompleted() == Index + 1; } });
	}

	Steps.Add({ TEXT("the other computers switch off"), [] {},
		[=, this]
		{
			bool bAllOff = true;
			for (int32 Index = Needed; Index < Terminals.Num(); ++Index)
			{
				bAllOff &= !Terminals[Index]->IsEnabledForMatch() && !Terminals[Index]->IsCompleted() && !Terminals[Index]->IsHidden();
			}
			return bAllOff && (Students.Num() < 3 || (!Students[2]->GetInteraction()->GetActiveTarget() && Terminals[Needed]->GetInteractable()->GetProgress() > 0.f));
		} });
	Steps.Add({ TEXT("bell rings and the teacher speeds up"), [] {},
		[=, this]
		{
			const float Wanted = UIVMatchConfig::Get(this).TeacherSpeed * UIVMatchConfig::Get(this).BellSpeedMultiplier;
			return Match->IsBellRinging() && FMath::IsNearlyEqual(Teacher->GetCharacterMovement()->MaxWalkSpeed, Wanted, 1.f);
		} });
	Steps.Add({ TEXT("wrong digit locks the door"),
		[=, this]
		{
			PlaceNear(Teacher, TeacherHome, 0.0);
			PlaceNear(A, Door->GetActorLocation() - Door->GetActorForwardVector() * 130.0, 0.0);
		},
		[=, this] { return Match->GetPhase() == EIVMatchPhase::ExitPowered && Door->IsLocked(); } });
	Steps.Add({ TEXT("correct password opens the door"), [] {}, [=, this] { return Door->IsOpen(); } });
	Steps.Add({ TEXT("first student escapes"),
		[=, this] { PlaceNear(A, Door->GetEscapeZone()->GetComponentLocation(), 0.0); },
		[=] { return StateOf(A) == EIVStudentState::Escaped && Match->GetPhase() == EIVMatchPhase::ExitPowered; } });
	for (int32 Index = 1; Index < Students.Num(); ++Index)
	{
		AIVStudentCharacter* Next = Students[Index];
		const bool bLast = Index == Students.Num() - 1;
		Steps.Add({ FString::Printf(TEXT("student %d escapes%s"), Index + 1, bLast ? TEXT(", match ends") : TEXT("")),
			[=, this] { PlaceNear(Next, Door->GetEscapeZone()->GetComponentLocation(), 0.0); },
			[=]
			{
				const EIVMatchResult Wanted = Index == 1 ? EIVMatchResult::StudentWin : EIVMatchResult::StudentPerfect;
				return StateOf(Next) == EIVStudentState::Escaped && Match->GetEscapedCount() == Index + 1
					&& (Match->GetPhase() == EIVMatchPhase::Finished) == bLast && (!bLast || Match->GetResult() == Wanted);
			} });
	}
}

// ---------------------------------------------------------------- 新机制场景

void UIVSmokeTest::BuildMechanicsSteps()
{
	AIVStudentCharacter* Scholar = FindStudent(EIVStudentRole::Scholar);
	AIVStudentCharacter* Athlete = FindStudent(EIVStudentRole::Athlete);
	AIVStudentCharacter* Monitor = FindStudent(EIVStudentRole::Monitor);
	Expect(Scholar && Athlete && Monitor, TEXT("scholar, athlete and monitor are all in play"));
	TActorIterator<AIVVaultPoint> VaultIt(GetWorld());
	AIVVaultPoint* Vault = VaultIt ? *VaultIt : nullptr;
	Expect(Vault != nullptr, TEXT("map has a vault point"));
	AIVComputerTerminal* Terminal = Terminals[0];
	AIVComputerTerminal* Second = Terminals[1];
	const FVector TeacherHome = Teacher->GetActorLocation();
	FVector Lane = FVector::ZeroVector;
	Expect(FindLane(TeacherHome, Lane), TEXT("found an open lane to run in"));
	if (bFailed)
	{
		return;
	}

	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const auto SpeedIs = [](const AIVCharacterBase* Character, float Wanted) { return FMath::IsNearlyEqual(Character->GetCharacterMovement()->MaxWalkSpeed, Wanted, 1.f); };
	const auto Config = [this]() -> UIVMatchConfig& { return const_cast<UIVMatchConfig&>(UIVMatchConfig::Get(this)); };
	const auto OpenVent = [this]() -> AIVVent*
	{
		for (AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
		{
			if (Vent->IsOpen())
			{
				return Vent;
			}
		}
		return nullptr;
	};
	// 每帧比较破解进度：校准的奖罚是一次性的跳变，比正常增长大得多
	const auto Track = [=, this]
	{
		const float Progress = Terminal->GetInteractable()->GetProgress();
		LargestGain = FMath::Max(LargestGain, Progress - LastProgress);
		LargestLoss = FMath::Max(LargestLoss, LastProgress - Progress);
		LastProgress = Progress;
	};
	const auto ResetTrack = [=, this]
	{
		// 进度接近 0 时扣不动，量不到“失败扣进度”，所以先补一点
		if (Terminal->GetInteractable()->GetProgress() < 0.2f)
		{
			Terminal->GetInteractable()->AddProgress(0.3f, 0.5f);
		}
		LastProgress = Terminal->GetInteractable()->GetProgress();
		LargestGain = LargestLoss = 0.f;
	};

	const auto IsHacking = [=] { return Scholar->GetInteraction()->GetActiveTarget() == Terminal->GetInteractable(); };
	const auto StepSeconds = [this] { return GetWorld()->GetTimeSeconds() - StepStartTime; };
	Steps.Add({ TEXT("holding the left button hacks"),
		[=, this]
		{
			PlaceNear(Scholar, Terminal->GetActorLocation(), 130.0);
			GiveOrders(TEXT("Scholar=Hold,CalibPerfect"));
		},
		[=] { return StepSeconds() > 2.0 && Terminal->GetInteractable()->GetProgress() > 0.f && IsHacking(); } });
	Steps.Add({ TEXT("letting go stops at once"), [this] { GiveOrders(TEXT("Scholar=")); },
		[=] { return !IsHacking() && StepSeconds() > 0.5; } });
	Steps.Add({ TEXT("hacking again"), [this] { GiveOrders(TEXT("Scholar=Hold,CalibPerfect")); }, [=] { return IsHacking() && StepSeconds() > 0.5; } });
	Steps.Add({ TEXT("moving stops the hack with the button still down"), [this] { GiveOrders(TEXT("Scholar=Hold,Run")); },
		[=] { return !IsHacking() && Scholar->GetVelocity().Size2D() > 50.0; } });
	// 停稳了才放回去，不然惯性会把学生带离电脑
	Steps.Add({ TEXT("scholar stands still again"), [this] { GiveOrders(TEXT("Scholar=Hold")); }, [=] { return StepSeconds() > 0.4 && Scholar->GetVelocity().IsNearlyZero(); } });
	Steps.Add({ TEXT("the hack does not come back by itself"),
		[=, this]
		{
			PlaceNear(Scholar, Terminal->GetActorLocation(), 130.0);
			bCameBack = false;
		},
		[=, this] { bCameBack |= StepSeconds() > 0.5 && IsHacking(); return StepSeconds() > 1.5 && !bCameBack && Terminal->GetInteractable()->IsInRange(*Scholar); } });
	Steps.Add({ TEXT("perfect calibration gives bonus progress"),
		[=, this]
		{
			ResetTrack();
			GiveOrders(TEXT("Scholar=Interact,CalibPerfect"));
		},
		[=, this] { Track(); return LargestGain > 0.015f; } });
	Steps.Add({ TEXT("missed calibration costs progress and pauses"),
		[=, this] { ResetTrack(); GiveOrders(TEXT("Scholar=Interact,CalibMiss")); },
		[=, this] { Track(); return LargestLoss > 0.01f && Scholar->GetCalibration()->IsPaused() && TeacherSaw(EIVRevealReason::CalibrationFailed); } });
	Steps.Add({ TEXT("ignored calibration counts as a miss"),
		[=, this] { ResetTrack(); GiveOrders(TEXT("Scholar=Interact")); },
		[=, this] { Track(); return LargestLoss > 0.01f && GetWorld()->GetTimeSeconds() - StepStartTime > 2.0; } });
	Steps.Add({ TEXT("walking away during calibration counts as a miss"),
		[=, this] { ResetTrack(); GiveOrders(TEXT("Scholar=Interact,CalibDodge")); },
		[=, this] { Track(); return LargestLoss > 0.01f && !Scholar->GetInteraction()->GetActiveTarget() && Scholar->GetVelocity().IsNearlyZero(); } });	// 停稳了才能放回去
	Steps.Add({ TEXT("focus doubles the calibration zone"),
		[=, this]
		{
			PlaceNear(Scholar, Terminal->GetActorLocation(), 130.0);
			GiveOrders(TEXT("Scholar=Ability0,Interact,CalibPerfect"));
		},
		[=]
		{
			return Scholar->GetAbilities()->GetCooldownRemaining(0) > 0.f
				&& FMath::IsNearlyEqual(Scholar->GetCalibration()->GetZoneSize(), Config().CalibrationZoneSize * 2.f, 0.001f);
		} });
	const auto CountVents = [this](bool bAppeared)
	{
		int32 Count = 0;
		for (const AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
		{
			Count += Vent->HasAppeared() == bAppeared && Vent->IsHidden() != bAppeared ? 1 : 0;
		}
		return Count;
	};
	Expect(CountVents(false) == 3, TEXT("vents are hidden at the start"));
	Steps.Add({ TEXT("two terminals finish, closed vents appear"),
		[=, this]
		{
			Config().DecodeSeconds = 1.f;
			PlaceNear(Monitor, Second->GetActorLocation(), 130.0);
			GiveOrders(TEXT("Scholar=Interact,CalibPerfect;Monitor=Interact,CalibPerfect"));
		},
		[=] { return Terminal->IsCompleted() && Second->IsCompleted() && CountVents(true) == 3 && !OpenVent(); } });

	Steps.Add({ TEXT("running fills noise and reveals the runner"),
		[=, this]
		{
			PeakNoise = 0.f;
			PlaceNear(Athlete, Lane, 0.0);
			GiveOrders(TEXT("Athlete=Run"));
		},
		[=, this]
		{
			const float Noise = Athlete->GetNoise()->GetNoiseRatio();
			PeakNoise = FMath::Max(PeakNoise, Noise);
			return PeakNoise > 0.8f && Noise < 0.3f && TeacherSaw(EIVRevealReason::Noise);
		} });
	Steps.Add({ TEXT("sprint speeds the athlete up"),
		[=, this] { GiveOrders(TEXT("Athlete=Run,Ability0")); },
		[=] { return SpeedIs(Athlete, Config().StudentRunSpeed * 1.3f) && Athlete->GetVelocity().Size2D() > 460.0; } });
	Steps.Add({ TEXT("cover speeds a teammate up"),
		[=, this]
		{
			PlaceNear(Athlete, Lane, 0.0);
			PlaceNear(Monitor, Lane, 200.0);
			GiveOrders(TEXT("Athlete=Run;Monitor=Ability0"));
		},
		[=] { return SpeedIs(Athlete, Config().StudentRunSpeed * 1.2f); } });
	Steps.Add({ TEXT("athlete is running before the roll call"),
		[=, this]
		{
			PlaceNear(Monitor, Second->GetActorLocation(), 130.0);
			PlaceNear(Athlete, Lane, 0.0);
			PlaceNear(Teacher, Lane + FVector(600.0, 0.0, 0.0), 0.0);
			GiveOrders(TEXT("Athlete=Run"));
		},
		[=, this] { return Athlete->GetVelocity().Size2D() > Config().StudentRunSpeed * 0.5f; } });
	Steps.Add({ TEXT("teacher sees fresh footprints"),
		[=, this]
		{
			GiveOrders(TEXT("Athlete=Run;Teacher=Aim"));
			// 老师会挡住身后的脚印，截图用一个俯视的镜头
			ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Lane + FVector(420.0, 0.0, 160.0), FRotator(-38.0, 180.0, 0.0));
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera);
			bHitMidway = false;
		},
		[=, this]
		{
			if (!bHitMidway && StepSeconds() > 1.8)
			{
				bHitMidway = true;
				Shot(TEXT("footprints"));
			}
			const TActorIterator<AIVFootprints> Prints(GetWorld());
			// 只有老师那台电脑有脚印；老师不是房主时，由他自己的日志证明
			APlayerController* Host = GetWorld()->GetFirstPlayerController();
			const bool bDone = StepSeconds() > 2.2 && (Host->GetPawn() != Teacher || (Prints && Prints->GetNumVisible() >= 5));
			if (bDone)
			{
				Host->SetViewTarget(Host->GetPawn());
			}
			return bDone;
		} });
	Steps.Add({ TEXT("teacher uses both abilities"),
		[this] { GiveOrders(TEXT("Athlete=Run;Teacher=Aim,Ability0,AimCast")); },
		[=, this, bShot = false]() mutable
		{
			if (!bShot && StepSeconds() > 0.52)
			{
				Shot(TEXT("roll_call_bolts"));
				bShot = true;
			}
			return SpeedIs(Athlete, Config().StudentRunSpeed * 0.65f) && Teacher->GetAbilities()->GetCooldownRemaining(0) > 0.f
				&& TeacherSaw(EIVRevealReason::RollCall);
		} });

	Steps.Add({ TEXT("runner stops"), [this] { GiveOrders(TEXT("Athlete=")); },
		[=, this, bShot = false]() mutable
		{
			if (!bShot && StepSeconds() > 0.65)
			{
				Shot(TEXT("no_running_marks"));
				bShot = true;
				return false;
			}
			return Athlete->GetVelocity().IsNearlyZero() && StepSeconds() > 0.7;
		} });
	Steps.Add({ TEXT("one tap is enough to climb over"),
		[=, this]
		{
			PlaceNear(Teacher, TeacherHome, 0.0);
			PlaceNear(Athlete, Vault->GetActorLocation() + Vault->GetActorForwardVector() * 100.0, 0.0);
			GiveOrders(TEXT("Athlete=Tap"));
		},
		[=] { return FVector::DotProduct(Athlete->GetActorLocation() - Vault->GetActorLocation(), Vault->GetActorForwardVector()) < -50.0 && !Athlete->IsManeuvering() && Athlete->GetCharacterMovement()->IsMovingOnGround(); } });
	Steps.Add({ TEXT("three vaults block the vault point"),
		[=, this]
		{
			// 上一步已经翻过一次，从对面开始，再翻两次就到上限
			PlaceNear(Athlete, Vault->GetActorLocation() - Vault->GetActorForwardVector() * 100.0, 0.0);
			GiveOrders(TEXT("Athlete=Interact"));
		},
		[=] { return Athlete->IsVaultBlocked(Vault) && !Athlete->IsManeuvering() && FVector::DotProduct(Athlete->GetActorLocation() - Vault->GetActorLocation(), Vault->GetActorForwardVector()) < -50.0; } });
	// 受击判定：翻到一半、架子还没倒下时都打得到
	const auto WatchHit = [this](const AIVStudentCharacter* Student)
	{
		if (!bHitMidway && Student->IsManeuvering() && Student->GetStatus()->GetState() == EIVStudentState::Warned)
		{
			bHitMidway = true;
			Shot(TEXT("midway_") + FString::FromInt(StepIndex));
		}
		return bHitMidway && !Student->IsManeuvering() && Student->GetCharacterMovement()->IsMovingOnGround();
	};
	Steps.Add({ TEXT("teacher hits a student halfway over the counter"),
		[=, this]
		{
			bHitMidway = false;
			PlaceNear(Athlete, Lane, 0.0);
			PlaceNear(Monitor, Vault->GetActorLocation() + Vault->GetActorForwardVector() * 100.0, 0.0);
			PlaceNear(Teacher, Vault->GetActorLocation() - Vault->GetActorForwardVector() * 175.0, 0.0);
			Teacher->SetActorRotation(FRotator(0.0, (Vault->GetActorLocation() - Teacher->GetActorLocation()).Rotation().Yaw, 0.0));
			GiveOrders(TEXT("Athlete=;Monitor=TapLater;Teacher=Aim,HitClimber"));
		},
		[=] { return WatchHit(Monitor); } });
	// 找一个旁边站得下学生和老师的架子
	AIVBookCart* Shelf = nullptr;
	FVector ShelfSide = FVector::ZeroVector;
	for (AIVBookCart* Cart : TActorRange<AIVBookCart>(GetWorld()))
	{
		for (const double Side : { 1.0, -1.0 })
		{
			const FVector Out = Cart->GetActorForwardVector() * Side;
			const FVector Base(Cart->GetActorLocation().X, Cart->GetActorLocation().Y, 100.0);
			if (!Shelf && !GetWorld()->SweepTestByChannel(Base + Out * 100.0, Base + Out * 280.0, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(45.f, 88.f)))
			{
				Shelf = Cart;
				ShelfSide = Out;
			}
		}
	}
	Expect(Shelf != nullptr, TEXT("map has a shelf with room beside it"));
	Steps.Add({ TEXT("teacher hits a student pushing the shelf"),
		[=, this]
		{
			bHitMidway = false;
			PlaceNear(Monitor, Second->GetActorLocation(), 130.0);
			PlaceNear(Scholar, Shelf->GetActorLocation() + ShelfSide * 105.0, 0.0);
			PlaceNear(Teacher, Shelf->GetActorLocation() + ShelfSide * 265.0, 0.0);
			Teacher->SetActorRotation(FRotator(0.0, (Shelf->GetActorLocation() - Teacher->GetActorLocation()).Rotation().Yaw, 0.0));
			GiveOrders(TEXT("Monitor=;Scholar=TapLater;Teacher=Aim,HitClimber"));
		},
		[=] { return WatchHit(Scholar) && Shelf->GetCartState() == EIVCartState::Dropped; } });
	Steps.Add({ TEXT("student climbs over the fallen shelf"),
		[=, this]
		{
			PlaceNear(Teacher, TeacherHome, 0.0);
			GiveOrders(TEXT("Teacher=;Scholar=Tap"));
		},
		[=]
		{
			return FVector::DotProduct(Scholar->GetActorLocation() - Shelf->GetActorLocation(), ShelfSide) < -50.0
				&& !Scholar->IsManeuvering() && Scholar->GetCharacterMovement()->IsMovingOnGround();
		} });
	// 攻击：同样的距离，点一下打不到，蓄满才打得到；挥空都会变慢
	const auto FaceStudent = [=, this](AIVStudentCharacter* Student, double Distance)
	{
		PlaceNear(Student, Lane, 0.0);
		PlaceNear(Teacher, Lane + FVector(Distance, 0.0, 0.0), 0.0);
		Teacher->SetActorRotation(FRotator(0.0, 180.0, 0.0));
	};
	const auto WatchedBy = [](const AIVStudentCharacter* Student) -> const AActor* { return Student->GetController<APlayerController>()->GetViewTarget(); };
	constexpr double JustOutOfReach = 275.0;
	Steps.Add({ TEXT("a quick swing misses and slows the teacher"),
		[=, this]
		{
			PlaceNear(Scholar, Second->GetActorLocation(), 130.0);
			FaceStudent(Athlete, JustOutOfReach);
			GiveOrders(TEXT("Scholar=;Teacher=Aim,TapSwing"));
		},
		[=, this] { return Athlete->GetStatus()->GetState() == EIVStudentState::Healthy && Teacher->HasSpeedReason(EIVSpeedReason::Recover) && SpeedIs(Teacher, Config().TeacherSpeed * Config().AttackMissSpeed); } });
	Steps.Add({ TEXT("a charged swing reaches further"),
		[=, this]
		{
			FaceStudent(Athlete, JustOutOfReach);
			GiveOrders(TEXT("Teacher=Aim,ChargeSwing"));
		},
		[=] { return Athlete->GetStatus()->GetState() == EIVStudentState::Warned; } });
	Steps.Add({ TEXT("teacher picks the student up"),
		[=, this]
		{
			Athlete->GetStatus()->ApplyHit();
			Athlete->GetStatus()->TrySetState(EIVStudentState::Downed);	// 刚被打中，还在无敌时间里
			PlaceNear(Teacher, Athlete->GetActorLocation(), 110.0);
			GiveOrders(TEXT("Teacher=Interact"));
		},
		[=, this] { return Teacher->GetCarriedStudent() == Athlete && WatchedBy(Athlete) == Teacher && StepSeconds() > 1.0; } });
	Steps.Add({ TEXT("tapping A and D breaks free and staggers the teacher"),
		[this] { GiveOrders(TEXT("Teacher=;Athlete=Struggle")); },
		[=, this]
		{
			// 不按要 15 秒；一秒按十下，应该快得多
			return Athlete->GetStatus()->GetState() == EIVStudentState::Warned && !Teacher->GetCarriedStudent() && WatchedBy(Athlete) == Athlete
				&& Teacher->HasSpeedReason(EIVSpeedReason::Stagger) && !Teacher->CanAct() && StepSeconds() < Config().StruggleSeconds * 0.7;
		} });
	Steps.Add({ TEXT("the hurt student limps"),
		[=, this] { PlaceNear(Teacher, TeacherHome, 0.0); PlaceNear(Athlete, Lane, 0.0); GiveOrders(TEXT("Athlete=Run"));
			ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Lane + FVector(120.0, -330.0, 30.0), FRotator(-6.0, 90.0, 0.0));
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
			GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera);
			LimpShots = 0;
		},
		[=, this]
		{
			// 侧面连拍，看得出一拐一拐
			if (LimpShots < 6 && StepSeconds() > 0.45 + LimpShots * 0.11)
			{
				Shot(TEXT("limp_") + FString::FromInt(LimpShots++));
			}
			const bool bDone = StepSeconds() > 2.5 && Athlete->GetVelocity().Size2D() > Config().StudentRunSpeed * 0.9f;
			if (bDone)
			{
				APlayerController* Host = GetWorld()->GetFirstPlayerController();
				Host->SetViewTarget(Host->GetPawn());
			}
			return bDone;
		} });
	const TSharedRef<TArray<float>> Detention = MakeShared<TArray<float>>();
	Steps.Add({ TEXT("teacher catches the student again"),
		[=, this]
		{
			Athlete->GetStatus()->TrySetState(EIVStudentState::Downed);
			PlaceNear(Teacher, Athlete->GetActorLocation(), 110.0);
			GiveOrders(TEXT("Athlete=;Teacher=Interact"));
		},
		[=, this] { return Teacher->GetCarriedStudent() == Athlete; } });
	Steps.Add({ TEXT("student is seated"),
		[=, this] { PlaceNear(Teacher, Chair->GetActorLocation(), 130.0); },
		[=, this] { return Chair->GetOccupant() == Athlete && WatchedBy(Athlete) == Athlete; } });
	Steps.Add({ TEXT("detention crawls while the teacher stays near"),
		[=, this]
		{
			GiveOrders(TEXT("Teacher="));
			Detention->Add(Athlete->GetStatus()->GetDetentionProgress());
		},
		[=] { return StepSeconds() > 3.0 && Athlete->GetStatus()->GetState() == EIVStudentState::Detained; } });
	Steps.Add({ TEXT("detention runs normally once the teacher leaves"),
		[=, this]
		{
			Detention->Add(Athlete->GetStatus()->GetDetentionProgress());
			PlaceNear(Teacher, FVector::Dist(TeacherHome, Chair->GetActorLocation()) > 1000.0 ? TeacherHome : Lane, 0.0);
		},
		[=]
		{
			if (StepSeconds() < 3.0)
			{
				return false;
			}
			const float Near = (*Detention)[1] - (*Detention)[0];
			const float Away = Athlete->GetStatus()->GetDetentionProgress() - (*Detention)[1];
			UE_LOG(LogIV, Display, TEXT("SMOKE detention in 3 s: %.4f with the teacher near, %.4f without"), Near, Away);
			return Near > 0.f && Near < Away * 0.4f;
		} });
	Steps.Add({ TEXT("student leaves the chair"), [=] { Athlete->GetStatus()->TrySetState(EIVStudentState::Warned); Athlete->GetStatus()->TrySetState(EIVStudentState::Healthy); },
		[=, this] { return !Chair->GetOccupant() && StepSeconds() > 0.5; } });
	Steps.Add({ TEXT("downed student recovers to the limit only"),
		[=, this]
		{
			GiveOrders(TEXT("Athlete="));
			PlaceNear(Athlete, Lane, 0.0);
			// 刚离开椅子有 3 秒打不中，所以直接改状态
			Athlete->GetStatus()->TrySetState(EIVStudentState::Warned);
			Athlete->GetStatus()->TrySetState(EIVStudentState::Downed);
		},
		[=, this]
		{
			const float Progress = Athlete->GetHealTarget()->GetProgress();
			return Athlete->GetStatus()->GetState() == EIVStudentState::Downed && GetWorld()->GetTimeSeconds() - StepStartTime > 4.0
				&& FMath::IsNearlyEqual(Progress, Config().SelfRecoverMax, 0.01f);
		} });
	Steps.Add({ TEXT("teammate helps the downed student up"),
		[=, this]
		{
			PlaceNear(Monitor, Athlete->GetActorLocation(), 110.0);
			Monitor->SetActorRotation(Monitor->GetActorRotation() + FRotator(0.0, 180.0, 0.0));
			GiveOrders(TEXT("Monitor=Interact"));
		},
		[=] { return IV::IsActiveState(Athlete->GetStatus()->GetState()); } });

	Steps.Add({ TEXT("vent opens for the last student"),
		[=, this]
		{
			GiveOrders(TEXT("Monitor="));
			Athlete->GetStatus()->TrySetState(EIVStudentState::Eliminated);
			Monitor->GetStatus()->TrySetState(EIVStudentState::Eliminated);
		},
		[=, this]
		{
			// 多等两秒，让出局的客户端切到观战镜头
			return OpenVent() && GetWorld()->GetTimeSeconds() - StepStartTime > 2.0;
		} });
	TSharedRef<TWeakObjectPtr<AIVVent>> First = MakeShared<TWeakObjectPtr<AIVVent>>();
	Steps.Add({ TEXT("teacher shuts the vent"),
		[=, this]
		{
			*First = OpenVent();
			PlaceNear(Teacher, OpenVent()->GetActorLocation(), 120.0);
			GiveOrders(TEXT("Teacher=Interact"));
		},
		[=] { return !First->Get()->IsOpen(); } });
	Steps.Add({ TEXT("another vent opens later"),
		[=, this] { GiveOrders(TEXT("Teacher=")); PlaceNear(Teacher, TeacherHome, 0.0); },
		[=] { return OpenVent() && OpenVent() != First->Get(); } });
	Steps.Add({ TEXT("last student escapes through the vent with one press"),
		[=, this] { PlaceNear(Scholar, OpenVent()->GetActorLocation(), 120.0); GiveOrders(TEXT("Scholar=TapLater")); },
		[=]
		{
			return Scholar->GetStatus()->GetState() == EIVStudentState::Escaped && Match->GetPhase() == EIVMatchPhase::Finished
				&& Match->GetResult() == EIVMatchResult::TeacherWin;
		} });
}

AIVStudentCharacter* UIVSmokeTest::FindStudent(EIVStudentRole Role) const
{
	const TObjectPtr<AIVStudentCharacter>* Found = Students.FindByPredicate([Role](const AIVStudentCharacter* Student)
	{
		const AIVPlayerState* State = Student->GetPlayerState<AIVPlayerState>();
		return State && State->GetStudentRole() == Role;
	});
	return Found ? Found->Get() : nullptr;
}

bool UIVSmokeTest::TeacherSaw(EIVRevealReason Reason) const
{
	const AIVPlayerController* Controller = Teacher->GetController<AIVPlayerController>();
	return Controller && (!Controller->IsLocalController()
		|| Controller->GetRevealMarkers().ContainsByPredicate([Reason](const FIVRevealMarker& Marker) { return Marker.Reason == Reason; }));
}

bool UIVSmokeTest::FindLane(const FVector& AwayFrom, FVector& OutMiddle) const
{
	constexpr double HalfLength = 750.0;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(50.f, 85.f);
	for (double Y = 150.0; Y < 4400.0; Y += 50.0)
	{
		for (double X = 900.0; X < 5100.0; X += 100.0)
		{
			const FVector Middle(X, Y, 100.0);
			if (FVector::Dist2D(Middle, AwayFrom) > 2000.0
				&& !GetWorld()->SweepTestByChannel(Middle - FVector(HalfLength, 0.0, 0.0), Middle + FVector(HalfLength, 0.0, 0.0), FQuat::Identity, ECC_Pawn, Shape))
			{
				OutMiddle = Middle;
				return true;
			}
		}
	}
	return false;
}

void UIVSmokeTest::GiveOrders(const FString& Orders)
{
	FString Path;
	FParse::Value(FCommandLine::Get(), TEXT("IVOrders="), Path);
	bool bSaved = false;
	for (int32 Try = 0; Try < 50 && !bSaved; ++Try)
	{
		bSaved = FFileHelper::SaveStringToFile(Orders + TEXT(";END"), *Path);
		if (!bSaved)
		{
			FPlatformProcess::Sleep(0.01f);	// 别的进程正好在读
		}
	}
	Expect(bSaved, TEXT("orders written: ") + Orders);
}

void UIVSmokeTest::TickOrders(AIVPlayerController& Player)
{
	const AIVPlayerState* Own = Player.GetPlayerState<AIVPlayerState>();
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	AIVCharacterBase* Character = Player.GetPawn<AIVCharacterBase>();
	if (!Own || !Match->IsPlayPhase())
	{
		return;
	}
	for (const FIVRevealMarker& Marker : Player.GetRevealMarkers())
	{
		bool bKnown = false;
		LoggedReasons.Add(static_cast<uint8>(Marker.Reason), &bKnown);
		if (!bKnown)
		{
			UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL reveal %s"), *UEnum::GetValueAsString(Marker.Reason));
		}
	}
	if (!bSpectateLogged && IV::IsFinalState(Own->GetStudentState()) && Player.GetViewTarget() != Character && Cast<AIVStudentCharacter>(Player.GetViewTarget()))
	{
		bSpectateLogged = true;
		UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL spectating a teammate"));
	}

	if (const TActorIterator<AIVFootprints> Prints(GetWorld()); !bPrintsLogged && Prints && Prints->GetNumVisible() >= 5)
	{
		bPrintsLogged = true;
		UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL footprints are visible"));
	}
	int32 Outlines = 0;
	int32 OpenComputers = 0;
	for (const AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		const UPrimitiveComponent* Body = Terminal->FindComponentByClass<UMeshComponent>();
		Outlines += Body && Body->bRenderCustomDepth && Body->CustomDepthStencilValue == 1;
		OpenComputers += Terminal->IsEnabledForMatch() && !Terminal->IsCompleted();
	}
	if (Outlines != LoggedOutlines)
	{
		LoggedOutlines = Outlines;
		UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL %s sees %d of %d computers outlined"), Own->GetTeam() == EIVTeam::Teacher ? TEXT("teacher") : TEXT("student"), Outlines, OpenComputers);
	}
	// 每台电脑自己确认：被抱着时看老师，放开后看自己
	const bool bCarried = Own->GetStudentState() == EIVStudentState::Carried;
	if (bCarried && !bWatchedTeacher && Cast<AIVTeacherCharacter>(Player.GetViewTarget()))
	{
		bWatchedTeacher = true;
		Shot(TEXT("carried_view"));
		UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL carried: watching the teacher"));
	}
	else if (bWatchedTeacher && !bCarried && Character && Player.GetViewTarget() == Character)
	{
		bWatchedTeacher = false;
		UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL released: own view again"));
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const bool bSlowTick = Now >= NextOrderTime;
	if (bSlowTick)
	{
		NextOrderTime = Now + 0.1;
		FString Path;
		FString Text;
		if (FParse::Value(FCommandLine::Get(), TEXT("IVOrders="), Path) && FFileHelper::LoadFileToString(Text, *Path, FFileHelper::EHashOptions::None, FILEREAD_AllowWrite | FILEREAD_Silent)
			&& Text.EndsWith(TEXT(";END")))
		{
			const FString Key = (Own->GetTeam() == EIVTeam::Teacher ? FString(TEXT("Teacher")) : UEnum::GetValueAsString(Own->GetStudentRole()).RightChop(16)) + TEXT("=");
			FString NewOrders;
			TArray<FString> Parts;
			Text.ParseIntoArray(Parts, TEXT(";"));
			for (const FString& Part : Parts)
			{
				if (Part.StartsWith(Key))
				{
					NewOrders = Part.RightChop(Key.Len());
				}
			}
			if (NewOrders != OwnOrders)
			{
				OwnOrders = NewOrders;
				OrdersTime = Now;
				bDodged = false;
				bTapped = false;
			}
		}
	}
	if (AIVStudentCharacter* Caught = Cast<AIVStudentCharacter>(Character); Caught && bSlowTick && OwnOrders.Contains(TEXT("Struggle")) && Caught->GetStatus()->GetState() == EIVStudentState::Carried)
	{
		bStruggleRight = !bStruggleRight;
		Caught->GetStatus()->ServerStruggle(bStruggleRight);
	}
	if (!Character || !Character->CanAct())
	{
		return;
	}
	const auto Has = [this](const TCHAR* Order) { return OwnOrders.Contains(Order); };

	if (Has(TEXT("Run")))
	{
		Character->AddMovementInput(FVector(FMath::Fmod(Now, 2.4) < 1.2 ? 1.0 : -1.0, 0.0, 0.0));
	}
	if (Has(TEXT("Aim")))
	{
		const AIVStudentCharacter* Nearest = nullptr;
		for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
		{
			if (!Nearest || Student->GetDistanceTo(Character) < Nearest->GetDistanceTo(Character))
			{
				Nearest = Student;
			}
		}
		if (Nearest)
		{
			Player.SetControlRotation(FRotator(0.0, (Nearest->GetActorLocation() - Character->GetActorLocation()).Rotation().Yaw, 0.0));
		}
	}
	if (const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Character); Student && Student->GetCalibration()->IsActive())
	{
		UIVCalibrationComponent* Calibration = Student->GetCalibration();
		if (!bCalibrationShot && Calibration->GetPointer() > 0.2f)
		{
			bCalibrationShot = true;
			Shot(TEXT("calibration"));
		}
		if (Has(TEXT("CalibPerfect")) && Calibration->GetPointer() >= Calibration->GetZoneStart() + Calibration->GetZoneSize() * 0.5f)
		{
			Calibration->Submit();
		}
		else if (Has(TEXT("CalibMiss")) && Calibration->GetPointer() > 0.1f)
		{
			Calibration->Submit();
		}
		// 指针到头的校准可能已被服务器判定完，只是通知还在路上，这时走开不会有结果
		else if (Has(TEXT("CalibDodge")) && !bDodged && Calibration->GetPointer() > 0.1f && Calibration->GetPointer() < 0.4f)
		{
			bDodged = true;
			UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL dodge at pointer %.2f"), Calibration->GetPointer());
		}
	}
	// 走开会立刻中断
	if (const UIVInteractableComponent* Active = Character->GetInteraction()->GetActiveTarget(); bDodged && Active)
	{
		Character->AddMovementInput((Character->GetActorLocation() - Active->GetOwner()->GetActorLocation()).GetSafeNormal2D());
	}
	UIVInteractionComponent* Interaction = Character->GetInteraction();
	Interaction->UpdateHoldKey(Has(TEXT("Hold")));	// 和真的按住左键走同一条路
	if (!bSlowTick)
	{
		return;
	}
	if (Has(TEXT("Ability0")) && Character->GetAbilities()->GetCooldownRemaining(0) <= 0.f)
	{
		Character->GetAbilities()->ServerActivate(0, nullptr);
	}
	// 按住 F 瞄准一会儿，对准了再放开；和真人走同一条路
	if (Has(TEXT("AimCast")) && Character->GetAbilities()->GetCooldownRemaining(1) <= 0.f)
	{
		if (Character->GetAimSlot() == INDEX_NONE && Now - AimTime > 0.5)
		{
			AimTime = Now;
			Character->PressAbility(1);
		}
		else if (Now - AimTime > 1.0 && Character->GetAimTarget())
		{
			Shot(TEXT("aiming"));
			UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL aimed cast"));
			Character->ReleaseAbility(1);
		}
	}
	if (AIVTeacherCharacter* Swinger = Cast<AIVTeacherCharacter>(Character); Swinger && !bTapped && Now - OrdersTime > 0.8)
	{
		if (Has(TEXT("TapSwing")))
		{
			bTapped = true;
			Swinger->OnAttackPressed();
			Swinger->OnAttackReleased();
		}
		else if (Has(TEXT("ChargeSwing")))
		{
			if (Swinger->GetCharge() >= 1.f)
			{
				bTapped = true;
				Shot(TEXT("charged"));
				Swinger->OnAttackReleased();
			}
			else if (!Swinger->IsCharging())
			{
				Swinger->OnAttackPressed();
			}
		}
	}
	if (AIVTeacherCharacter* OwnTeacher = Cast<AIVTeacherCharacter>(Character); OwnTeacher && Has(TEXT("HitClimber")))
	{
		for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
		{
			if (Student->IsManeuvering())
			{
				OwnTeacher->RequestAttack();
				break;
			}
		}
	}
	if (Has(TEXT("Hold")))
	{
		return;
	}
	if (Has(TEXT("Tap")))
	{
		// TapLater：等老师的客户端也读到命令、转好身
		if (!bTapped && (!Has(TEXT("TapLater")) || Now - OrdersTime > 0.8) && Interaction->FindBestTarget())
		{
			bTapped = true;
			Interaction->RequestStart();
			Interaction->RequestStop();	// 马上放开
		}
	}
	else if (Has(TEXT("Interact")) && !bDodged)
	{
		if (!Interaction->GetActiveTarget() && Interaction->FindBestTarget())
		{
			Interaction->RequestStart();
		}
	}
	else if (Interaction->GetActiveTarget())
	{
		Interaction->RequestStop();
	}
}

void UIVSmokeTest::CheckFacing()
{
	constexpr double TurnSeconds = 0.6;
	const double Now = GetWorld()->GetTimeSeconds();
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		const UIVInteractableComponent* Target = Student->GetInteraction()->GetActiveTarget();
		const AActor* Object = Target ? Target->GetOwner() : nullptr;
		if (!Object || !(Object->IsA<AIVStudentCharacter>() || Object->IsA<AIVDetentionChair>()) || Student->GetVelocity().Size2D() > 10.0)
		{
			HelpingSince.Remove(Student);
			continue;
		}
		double& Since = HelpingSince.FindOrAdd(Student, Now);
		if (Since > 0.0 && Now - Since > TurnSeconds)
		{
			Since = -1.0;	// 每次救人只检查一次
			const double Wanted = (Object->GetActorLocation() - Student->GetActorLocation()).Rotation().Yaw;
			const double Off = FMath::Abs(FRotator::NormalizeAxis(Wanted - Student->GetActorRotation().Yaw));
			if (Off > 10.0)
			{
				UE_LOG(LogIV, Error, TEXT("SMOKE helper is turned %.0f degrees away from the student"), Off);
			}
			UE_LOG(LogIV, Display, TEXT("SMOKE facing: local=%d chair=%d off by %.0f degrees"), Student->IsLocallyControlled(), Object->IsA<AIVDetentionChair>(), Off);
			Shot(FString::Printf(TEXT("facing_%s"), Object->IsA<AIVDetentionChair>() ? TEXT("rescue") : TEXT("heal")));
		}
	}
}

void UIVSmokeTest::TickCloseUp()
{
	static const bool bWanted = FParse::Param(FCommandLine::Get(), TEXT("IVCloseUp"));
	const double Now = GetWorld()->GetTimeSeconds();
	const AIVCharacterBase* Own = GetWorld()->GetFirstPlayerController()->GetPawn<AIVCharacterBase>();
	if (bWanted && Own && Own->IsInIntro())
	{
		if (Now >= NextCloseUp)
		{
			Shot(FString::Printf(TEXT("intro_%02d"), IntroShots++));	// 开场镜头，用玩家自己的画面
			NextCloseUp = Now + 0.3;
		}
		return;
	}
	if (!bWanted || !IsValid(Teacher) || Students.IsEmpty() || !IsValid(Students[0]))
	{
		return;
	}
	if (Teacher->GetCarriedStudent() && CloseUpCarrySeconds < 1.8f)
	{
		CloseUpCarrySeconds += GetWorld()->GetDeltaSeconds();
		if (CloseUpCarrySeconds < 1.8f)
		{
			Teacher->AddMovementInput(FRotator(0.0, CloseUpCarrySeconds * 200.0, 0.0).Vector());
		}
		else	// 绕完圈停下来，放回椅子旁边，不然会滑到够不着椅子
		{
			Teacher->GetCharacterMovement()->StopMovementImmediately();
			PlaceNear(Teacher, Chair->GetActorLocation(), 130.0);
		}
	}
	if (Now < NextCloseUp)
	{
		return;
	}
	// 先移动镜头，下一次才拍，让画面跟上
	const AActor* Target = (CloseUpIndex / 2) % 2 == 0 || Teacher->GetCarriedStudent() ? static_cast<const AActor*>(Teacher) : Students[0].Get();
	if (CloseUpIndex % 2 == 1)
	{
		Shot(FString::Printf(TEXT("close_%03d"), CloseUpIndex / 2));
	}
	else
	{
		ACameraActor* Camera = nullptr;
		for (ACameraActor* Existing : TActorRange<ACameraActor>(GetWorld()))
		{
			Camera = Existing->ActorHasTag(TEXT("CloseUp")) ? Existing : Camera;
		}
		if (!Camera)
		{
			Camera = GetWorld()->SpawnActor<ACameraActor>();
			Camera->Tags.Add(TEXT("CloseUp"));
			Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		}
		FVector Focus = Target->GetActorLocation();
		FVector Place = Focus + Target->GetActorForwardVector() * 190.0 + Target->GetActorRightVector() * 190.0 + FVector(0.0, 0.0, 60.0);
		if (GetWorld()->GetGameState<AIVGameState>()->GetPhase() == EIVMatchPhase::ExitPowered)
		{
			// 通电后拍大门的密码机：一张近的，一张远的
			Focus = Door->GetActorTransform().TransformPosition(FVector(-16.0, 176.0, 140.0));
			Place = Door->GetActorTransform().TransformPosition((CloseUpIndex / 2) % 2 == 0 ? FVector(-170.0, 130.0, 165.0) : FVector(-650.0, 0.0, 190.0));
		}
		Camera->SetActorLocationAndRotation(Place, (Focus - FVector(0.0, 0.0, 15.0) - Place).Rotation());
		GetWorld()->GetFirstPlayerController()->SetViewTarget(Camera);
	}
	++CloseUpIndex;
	NextCloseUp = Now + 0.12;
}

void UIVSmokeTest::Shot(const FString& Name) const
{
	FString Folder;
	if (FParse::Value(FCommandLine::Get(), TEXT("IVShots="), Folder))
	{
		FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
	}
}

void UIVSmokeTest::TickScenes(const AIVGameState& Match)
{
	const float Finisher = Match.GetFinisherTime();
	if (Finisher > 3.f && !bSceneChecked)
	{
		bSceneChecked = true;
		const FIVFinisher& Scene = Match.GetFinisher();
		const double Gap = Scene.Teacher && Scene.Student ? FVector::Dist2D(Scene.Teacher->GetActorLocation(), Scene.Student->GetActorLocation()) : 0.0;
		Expect(FMath::IsNearlyEqual(Gap, 105.0, 3.0), FString::Printf(TEXT("finisher: teacher and student are in place on this machine (%.0f cm)"), Gap));
	}
	float Collapse = -1.f;
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		Collapse = FMath::Max(Collapse, Student->IsLocallyControlled() ? Student->GetCollapseTime() : -1.f);
	}
	const bool bFinisher = Finisher >= 0.f && Finisher < 7.4f;
	// 截图会卡住一下，所以只拍关键的几刻，中间留时间让画面跑顺
	const float SceneTime = bFinisher ? Finisher : Collapse;
	bool bShoot = false;
	for (const float Moment : { 0.6f, 1.2f, 1.75f, 2.12f, 2.9f, 3.6f, 4.19f, 4.75f, 5.1f, 5.61f, 6.05f, 6.6f, 7.2f })
	{
		bShoot |= LastSceneTime < Moment && SceneTime >= Moment;
	}
	LastSceneTime = SceneTime;
	if (bShoot)
	{
		Shot(FString::Printf(TEXT("scene_%s_%03d"), bFinisher ? TEXT("finisher") : TEXT("collapse"), FMath::RoundToInt32((bFinisher ? Finisher : Collapse) * 100.f)));
	}
}

void UIVSmokeTest::BuildTeacherWinSteps()
{
	// 主机有画面，让他当坐椅子的那个，才拍得到本人的镜头
	Students.StableSort([](const AIVStudentCharacter& Left, const AIVStudentCharacter& Right) { return Left.IsLocallyControlled() && !Right.IsLocallyControlled(); });
	AIVStudentCharacter* A = Students[0];
	AIVStudentCharacter* B = Students[1];
	AIVStudentCharacter* C = Students.IsValidIndex(2) ? Students[2].Get() : nullptr;
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	TActorIterator<AIVBookCart> CartIt(GetWorld());
	AIVBookCart* Cart = CartIt ? *CartIt : nullptr;
	Expect(Cart != nullptr, TEXT("map has a book cart"));
	const FVector HomeA = A->GetActorLocation();
	const auto StateOf = [](const AIVStudentCharacter* Student) { return Student->GetStatus()->GetState(); };

	Steps.Add({ TEXT("student drops cart, teacher is stunned"),
		[=, this]
		{
			// 分站两侧，间距超过自动攻击的 200
			PlaceNear(Teacher, Cart->GetActorLocation() + Cart->GetActorForwardVector() * 105.0, 0.0);
			PlaceNear(A, Cart->GetActorLocation() - Cart->GetActorForwardVector() * 135.0, 0.0);
		},
		[=, this] { return Cart->GetCartState() == EIVCartState::Dropped && !Teacher->CanAct(); } });
	Steps.Add({ TEXT("teacher breaks the cart"),
		[=, this] { PlaceNear(A, HomeA, 0.0); },
		[=] { return Cart->GetCartState() == EIVCartState::Broken; } });
	Steps.Add({ TEXT("teacher downs and picks up first student"),
		[=, this] { PlaceNear(Teacher, A->GetActorLocation(), 120.0); },
		[=, this]
		{
			// 第一次命中后老师可能差一点够不到，保持贴近
			if (IV::IsActiveState(StateOf(A)) && Teacher->GetDistanceTo(A) > 190.f)
			{
				PlaceNear(Teacher, A->GetActorLocation(), 120.0);
			}
			return Teacher->GetCarriedStudent() == A;
		} });
	Steps.Add({ TEXT("teacher seats first student"),
		[=, this] { PlaceNear(Teacher, Chair->GetActorLocation(), 130.0); },
		[=] { return StateOf(A) == EIVStudentState::Detained; } });
	if (FParse::Param(FCommandLine::Get(), TEXT("IVChairEnd")))
	{
		Steps.Add({ TEXT("only the seated student is left, the last scene is on the chair"),
			[=] { B->GetStatus()->TrySetState(EIVStudentState::Escaped); },
			[=] { return Match->GetPhase() == EIVMatchPhase::Closing && StateOf(A) == EIVStudentState::Eliminated && A->GetCollapseTime() > 3.f; } });
		Steps.Add({ TEXT("then the result"), [] {},
			[=] { return Match->GetPhase() == EIVMatchPhase::Finished && A->GetCollapseTime() > 4.4f && !A->IsHidden(); } });
		return;
	}
	Steps.Add({ TEXT("out of time on the chair, the student faints and stays"),
		[=] { A->GetStatus()->AdvanceDetention(1000.f); },
		[=, this]
		{
			return StateOf(A) == EIVStudentState::Eliminated && A->GetCollapseTime() > 5.5f && !A->IsHidden() && !Chair->IsFree() && Chair->GetOccupant() == A
				&& !Chair->CanInteract(*Teacher) && !Chair->CanInteract(*B) && Match->IsPlayPhase();
		} });
	if (C)
	{
		Steps.Add({ TEXT("another student is down"),
			[=] { C->GetStatus()->TrySetState(EIVStudentState::Warned); C->GetStatus()->TrySetState(EIVStudentState::Downed); },
			[=] { return StateOf(C) == EIVStudentState::Downed && Match->IsPlayPhase() && !Match->GetLastStudent(); } });
	}
	Steps.Add({ TEXT("last student downed, the match goes on until the teacher acts"),
		[=, this] { PlaceNear(Teacher, B->GetActorLocation(), 120.0); },
		[=]
		{
			return Match->GetLastStudent() == B && Match->GetResult() == EIVMatchResult::None && (!C || StateOf(C) == EIVStudentState::Eliminated);
		} });
	Steps.Add({ TEXT("teacher presses E, the final lesson starts"), [] {},
		[=, this] { return Match->GetPhase() == EIVMatchPhase::Closing && Match->GetFinisherTime() > 1.f && !Teacher->GetCarriedStudent() && !Teacher->CanAct() && !B->CanAct(); } });
	Steps.Add({ TEXT("the match ends after the final lesson"), [] {},
		[=]
		{
			return Match->GetPhase() == EIVMatchPhase::Finished && Match->GetResult() == EIVMatchResult::TeacherPerfect && Match->GetFinisherTime() > 7.f
				&& StateOf(B) == EIVStudentState::Eliminated && !B->IsHidden();
		} });
}

bool UIVSmokeTest::PlaceNear(AIVCharacterBase* Character, const FVector& Target, double Radius) const
{
	for (int32 Index = 0; Index < 12; ++Index)
	{
		const FVector Direction = FRotator(0.0, Index * 30.0, 0.0).Vector();
		FVector Location = Target + Direction * Radius;
		Location.Z = 100.0;
		const FRotator Facing = Radius > 0.0 ? (-Direction).Rotation() : Character->GetActorRotation();
		// 引擎的 bIsATest 其实也会移动角色，所以直接正式传送
		if (Character->TeleportTo(Location, Facing))
		{
			return true;
		}
	}
	UE_LOG(LogIV, Error, TEXT("SMOKE could not place %s near %s"), *Character->GetName(), *Target.ToString());
	return false;
}

void UIVSmokeTest::LogLocalSummary(const AIVGameState& Match, const AIVPlayerController& Player) const
{
	const AIVPlayerState* Own = Player.GetPlayerState<AIVPlayerState>();
	int32 OthersWithDigits = 0;
	for (const APlayerState* Other : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Other);
		OthersWithDigits += State && State != Own && !State->GetRevealedDigits().IsEmpty();
	}
	UE_LOG(LogIV, Display, TEXT("SMOKE LOCAL client=%d team=%s digits=[%s] othersWithDigits=%d result=%s"),
		GetWorld()->GetNetMode() == NM_Client, *UEnum::GetValueAsString(Own->GetTeam()), *DigitsToString(Own->GetRevealedDigits()),
		OthersWithDigits, *UEnum::GetValueAsString(Match.GetResult()));
}

void UIVSmokeTest::Expect(bool bCondition, const FString& What)
{
	if (bCondition)
	{
		UE_LOG(LogIV, Display, TEXT("SMOKE ok: %s"), *What);
	}
	else
	{
		UE_LOG(LogIV, Error, TEXT("SMOKE failed: %s"), *What);
		bFailed = true;
	}
}

void UIVSmokeTest::Finish(const FString& Reason)
{
	bFinished = true;
	if (Reason.IsEmpty() && !bFailed)
	{
		UE_LOG(LogIV, Display, TEXT("SMOKE RESULT: PASS"));
	}
	else
	{
		UE_LOG(LogIV, Error, TEXT("SMOKE RESULT: FAIL (%s)"), *Reason);
		if (Teacher)
		{
			UE_LOG(LogIV, Error, TEXT("SMOKE teacher at %s facing %.0f, can act %d"), *Teacher->GetActorLocation().ToString(), Teacher->GetActorRotation().Yaw, Teacher->CanAct());
		}
		for (const AIVBookCart* Cart : TActorRange<AIVBookCart>(GetWorld()))
		{
			UE_LOG(LogIV, Error, TEXT("SMOKE shelf at %s: %s"), *Cart->GetActorLocation().ToString(), *UEnum::GetValueAsString(Cart->GetCartState()));
		}
		for (const AIVStudentCharacter* Student : Students)
		{
			UE_LOG(LogIV, Error, TEXT("SMOKE student %s at %s: %s"), *Student->GetName(), *Student->GetActorLocation().ToString(),
				*UEnum::GetValueAsString(Student->GetStatus()->GetState()));
		}
	}
	ExitTime = GetWorld()->GetTimeSeconds() + 4.0;
}
