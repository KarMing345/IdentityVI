#include "Dev/IVSmokeTest.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"
#include "Interactables/IVProps.h"
#include "Misc/CommandLine.h"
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
		if (Now > ExitTime)
		{
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	float ShotSeconds = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("IVShot="), ShotSeconds))
	{
		// 截图模式：不跑测试步骤，等着色器编译完后截一张带 HUD 的图
		if (World->GetNetMode() != NM_Client && Match->GetPhase() == EIVMatchPhase::WaitingForPlayers)
		{
			AssignTestTeams(*Match);
		}
		if (FPlatformTime::Seconds() - GStartTime > ShotSeconds)
		{
			if (World->GetNetMode() != NM_Client)
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots") / UEnum::GetValueAsString(Player->GetPlayerState<AIVPlayerState>()->GetTeam()).RightChop(9) + TEXT(".png"), true, false);
			}
			ExitTime = Now + 3.0;
		}
		return;
	}
	if (!bConfigApplied)
	{
		ApplyFastConfig(*Match);
		bConfigApplied = true;
	}
	if (World->GetNetMode() != NM_Client)
	{
		TickServer(*Match);
	}
	if (Now >= NextAutopilotTime)
	{
		NextAutopilotTime = Now + 0.25;
		TickAutopilot(*Player);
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
	Config.PrepareSeconds = 2.f;
	Config.DecodeSeconds = 2.f;
	Config.SecondsPerDigit = 0.4f;
	Config.WrongDigitLockSeconds = 1.f;
	Config.HealSeconds = 1.f;
	Config.AttackHitRecovery = 0.5f;
	Config.AttackMissRecovery = 0.5f;
}

void UIVSmokeTest::TickAutopilot(AIVPlayerController& Player)
{
	AIVCharacterBase* Character = Player.GetPawn<AIVCharacterBase>();
	if (!Character || !Character->CanAct())
	{
		return;
	}

	AIVTeacherCharacter* OwnTeacher = Cast<AIVTeacherCharacter>(Character);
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
			FParse::Param(FCommandLine::Get(), TEXT("IVTeacherWins")) ? BuildTeacherWinSteps() : BuildSteps();
			StepIndex = 0;
			StepStartTime = Now;
			Steps[0].Enter();
		}
		else if (Now > 120.0)
		{
			Finish(TEXT("players did not join in time"));
		}
		return;
	}

	if (Steps[StepIndex].IsDone())
	{
		UE_LOG(LogIV, Display, TEXT("SMOKE ok: %s (%.1fs)"), *Steps[StepIndex].Name, Now - StepStartTime);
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
	Expect(Students.Num() == 2, TEXT("two students spawned"));
	Expect(Chair && Door, TEXT("map has a chair and a door"));
	Expect(Terminals.Num() == 5, TEXT("five terminals enabled"));
	for (int32 A = 0; A < Terminals.Num(); ++A)
	{
		for (int32 B = A + 1; B < Terminals.Num(); ++B)
		{
			Expect(Terminals[A]->GetDistanceTo(Terminals[B]) >= 1500.f, FString::Printf(TEXT("terminals %d and %d are 15 m apart"), A, B));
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
		},
		[=, this] { return IV::IsActiveState(StateOf(A)) && !Chair->GetOccupant(); } });
	Steps.Add({ TEXT("teammate heals"),
		[=, this] { PlaceNear(B, A->GetActorLocation(), 110.0); },
		[=] { return StateOf(A) == EIVStudentState::Healthy; } });

	for (int32 Index = 0; Index < Terminals.Num(); ++Index)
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
			},
			[=] { return Terminal->IsCompleted() && Match->GetTerminalsCompleted() == Index + 1; } });
	}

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
	Steps.Add({ TEXT("second student escapes, match ends"),
		[=, this] { PlaceNear(B, Door->GetEscapeZone()->GetComponentLocation(), 0.0); },
		[=]
		{
			return Match->GetPhase() == EIVMatchPhase::Finished && Match->GetEscapedCount() == 2 && Match->GetResult() == EIVMatchResult::StudentWin;
		} });
}

void UIVSmokeTest::BuildTeacherWinSteps()
{
	AIVStudentCharacter* A = Students[0];
	AIVStudentCharacter* B = Students[1];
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
	Steps.Add({ TEXT("last active student downed, match ends at once"),
		[=, this] { PlaceNear(Teacher, B->GetActorLocation(), 120.0); },
		[=]
		{
			return Match->GetPhase() == EIVMatchPhase::Finished && Match->GetResult() == EIVMatchResult::TeacherPerfect
				&& StateOf(A) == EIVStudentState::Eliminated && StateOf(B) == EIVStudentState::Eliminated;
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
		for (const AIVStudentCharacter* Student : Students)
		{
			UE_LOG(LogIV, Error, TEXT("SMOKE student %s at %s: %s"), *Student->GetName(), *Student->GetActorLocation().ToString(),
				*UEnum::GetValueAsString(Student->GetStatus()->GetState()));
		}
	}
	ExitTime = GetWorld()->GetTimeSeconds() + 4.0;
}
