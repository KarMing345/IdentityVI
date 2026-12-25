#include "UI/IVMatchHUD.h"

#include "Abilities/IVAbility.h"
#include "CanvasItem.h"
#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"
#include "Interactables/IVProps.h"
#include "UObject/ConstructorHelpers.h"
#include "UI/IVUIKit.h"

namespace
{
	const FLinearColor PanelColor(0.012f, 0.045f, 0.11f, 0.78f);
	// 画面很亮，对局界面用深蓝底配浅色字
	const FLinearColor HudInk(1.f, 0.98f, 0.93f, 1.f);
	const FLinearColor HudMuted(0.72f, 0.80f, 0.90f, 1.f);
	const FLinearColor HudAccent(1.f, 0.66f, 0.10f, 1.f);
	const FLinearColor HudReadyInk(0.30f, 0.95f, 0.42f, 1.f);
	const FLinearColor HudTrim(1.f, 0.62f, 0.12f, 1.f);
	const FLinearColor TrackColor(0.f, 0.f, 0.f, 0.6f);
	const FLinearColor Red(0.90f, 0.10f, 0.07f, 1.f);
	const FLinearColor Blue(0.30f, 0.62f, 0.92f, 1.f);
	const FLinearColor Orange(1.f, 0.50f, 0.08f, 1.f);

	const TCHAR* StateText(EIVStudentState State)
	{
		switch (State)
		{
		case EIVStudentState::Healthy: return TEXT("OK");
		case EIVStudentState::Warned: return TEXT("Warned");
		case EIVStudentState::Downed: return TEXT("DOWN");
		case EIVStudentState::Carried: return TEXT("CAUGHT");
		case EIVStudentState::Detained: return TEXT("DETENTION");
		case EIVStudentState::Escaped: return TEXT("Escaped");
		default: return TEXT("Out");
		}
	}

	FLinearColor StateColor(EIVStudentState State)
	{
		switch (State)
		{
		case EIVStudentState::Healthy: return HudInk;
		case EIVStudentState::Escaped: return HudReadyInk;
		case EIVStudentState::Warned: return Orange;
		case EIVStudentState::Eliminated: return HudMuted;
		default: return Red;
		}
	}

	const TCHAR* RoleText(const AIVPlayerState& State)
	{
		if (State.GetTeam() == EIVTeam::Teacher)
		{
			return TEXT("Guru Disiplin");
		}
		switch (State.GetStudentRole())
		{
		case EIVStudentRole::Scholar: return TEXT("Scholar");
		case EIVStudentRole::Athlete: return TEXT("Athlete");
		case EIVStudentRole::Monitor: return TEXT("Monitor");
		default: return TEXT("Student");
		}
	}

	/** 交互提示，例如 "Hold E: hack the computer"。 */
	FString DescribeTarget(const AActor& Target, bool bTeacher)
	{
		if (Target.IsA<AIVComputerTerminal>())
		{
			return TEXT("Hold E: hack the computer");
		}
		if (const AIVExitDoor* Door = Cast<AIVExitDoor>(&Target))
		{
			return FString::Printf(TEXT("Hold E, then type digit %d of the password (0-9)"), Door->GetCorrectDigits() + 1);
		}
		if (Target.IsA<AIVDetentionChair>())
		{
			return bTeacher ? TEXT("E: put the student in detention") : TEXT("Hold E: rescue your teammate");
		}
		if (const AIVBookCart* Cart = Cast<AIVBookCart>(&Target))
		{
			return bTeacher ? TEXT("Hold E: kick the cart away") : Cart->GetCartState() == EIVCartState::Standing ? TEXT("Hold E: push the book cart over") : TEXT("Hold E: climb over");
		}
		if (Target.IsA<AIVVaultPoint>())
		{
			return TEXT("Hold E: climb over");
		}
		if (Target.IsA<AIVVent>())
		{
			return bTeacher ? TEXT("Hold E: shut the vent") : TEXT("Hold E: escape through the vent");
		}
		if (const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Target))
		{
			return bTeacher ? TEXT("E: pick up") : Student->GetStatus()->GetState() == EIVStudentState::Downed ? TEXT("Hold E: help them up") : TEXT("Hold E: heal");
		}
		return TEXT("E");
	}
}

AIVMatchHUD::AIVMatchHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Roboto(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	TextFont = Roboto.Object;
}

void AIVMatchHUD::DrawHUD()
{
	Super::DrawHUD();
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const AIVPlayerState* Own = PlayerOwner ? PlayerOwner->GetPlayerState<AIVPlayerState>() : nullptr;
	if (!Match || !Own || !Canvas || Canvas->ClipY < 1.f)
	{
		return;
	}
	Scale = Canvas->ClipY / 1080.f;
	ViewWidth = Canvas->ClipX / Scale;

	if (Match->GetPhase() == EIVMatchPhase::WaitingForPlayers)
	{
		Label(TEXT("Waiting for everyone to load..."), ViewWidth * 0.5f, 500.f, 24, HudInk, true);
		return;
	}
	DetectEvents(*Match, *Own);
	if (Match->GetPhase() == EIVMatchPhase::Finished)
	{
		DrawResult(*Match, *Own);
		return;
	}

	const bool bTeacher = Own->GetTeam() == EIVTeam::Teacher;
	const AIVCharacterBase* Character = PlayerOwner->GetPawn<AIVCharacterBase>();
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Character);
	const bool bSpectating = !bTeacher && IV::IsFinalState(Own->GetStudentState());

	if (Student && !bSpectating)
	{
		DrawHeartbeat(*Student);
	}
	if (bTeacher)
	{
		DrawTeacherMarkers();
		Box(ViewWidth * 0.5f - 3.f, 537.f, 6.f, 6.f, HudInk);
	}
	DrawSharedMarkers(*Match, bTeacher);
	DrawTopBar(*Match, *Own);
	DrawPlayers(*Match, *Own);
	if (!bTeacher)
	{
		DrawPassword(*Own);
	}
	if (bSpectating)
	{
		Label(Own->GetStudentState() == EIVStudentState::Escaped ? TEXT("You escaped!") : TEXT("You are out"), ViewWidth * 0.5f, 850.f, 30, StateColor(Own->GetStudentState()), true);
		Label(TEXT("Watching a teammate.  Left click: next teammate"), ViewWidth * 0.5f, 900.f, 18, HudInk, true);
	}
	else if (Character)
	{
		DrawAbilities(*Character);
		DrawInteraction(*Character);
	}
	if (Student && !bSpectating)
	{
		DrawNoise(*Student);
		DrawCalibration(*Student);
	}
	DrawToasts();
}

// ---------------------------------------------------------------- 事件 → 提示与音效

void AIVMatchHUD::DetectEvents(const AIVGameState& Match, const AIVPlayerState& Own)
{
	const bool bTeacher = Own.GetTeam() == EIVTeam::Teacher;
	if (Match.GetTerminalsCompleted() > SeenTerminals)
	{
		AddToast(bTeacher ? TEXT("A computer has been hacked") : TEXT("Password digit found"), Blue);
		IVFeedback::Play2D(this, TEXT("Digit"));
	}
	SeenTerminals = Match.GetTerminalsCompleted();

	if (Match.GetEscapedCount() > SeenEscaped)
	{
		AddToast(TEXT("A student escaped"), bTeacher ? Red : HudReadyInk);
	}
	SeenEscaped = Match.GetEscapedCount();

	if (Match.GetPhase() != SeenPhase)
	{
		SeenPhase = Match.GetPhase();
		if (SeenPhase == EIVMatchPhase::Decoding)
		{
			AddToast(bTeacher ? TEXT("Class is over. Go and find them!") : TEXT("The teacher is moving!"), HudAccent);
		}
		else if (SeenPhase == EIVMatchPhase::ExitPowered)
		{
			AddToast(bTeacher ? TEXT("The bell rings: the exits have power. You are faster!") : TEXT("The bell rings: type the password at an exit!"), HudAccent);
			IVFeedback::Play2D(this, TEXT("Bell"));
		}
	}

	if (Own.GetStudentState() != SeenState)
	{
		SeenState = Own.GetStudentState();
		if (SeenState == EIVStudentState::Downed)
		{
			AddToast(TEXT("You are down. Stay still to recover, a teammate must finish it"), Red);
		}
		else if (SeenState == EIVStudentState::Carried)
		{
			AddToast(TEXT("Struggling free..."), Red);
		}
	}

	bool bVentOpen = false;
	for (const AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
	{
		bVentOpen |= Vent->IsOpen();
	}
	if (bVentOpen && !bSeenVent)
	{
		AddToast(TEXT("A vent has opened somewhere"), Orange);
	}
	bSeenVent = bVentOpen;
}

void AIVMatchHUD::AddToast(const FString& Text, const FLinearColor& Color)
{
	constexpr double ToastSeconds = 4.0;
	constexpr int32 MaxToasts = 4;
	Toasts.Add({ Text, Color, GetWorld()->GetTimeSeconds() + ToastSeconds });
	if (Toasts.Num() > MaxToasts)
	{
		Toasts.RemoveAt(0);
	}
}

void AIVMatchHUD::DrawToasts()
{
	const double Now = GetWorld()->GetTimeSeconds();
	Toasts.RemoveAll([Now](const FToast& Toast) { return Toast.EndTime < Now; });
	float Y = 200.f;
	for (const FToast& Toast : Toasts)
	{
		Label(Toast.Text, ViewWidth * 0.5f, Y, 22, Toast.Color, true);
		Y += 38.f;
	}
}

// ---------------------------------------------------------------- 常驻信息

void AIVMatchHUD::DrawTopBar(const AIVGameState& Match, const AIVPlayerState& Own)
{
	const float Center = ViewWidth * 0.5f;
	Panel(Center - 260.f, 20.f, 520.f, 104.f);
	if (Match.GetPhase() == EIVMatchPhase::Preparing)
	{
		Label(TEXT("GET READY"), Center, 28.f, 28, HudAccent, true);
	}
	else
	{
		const int32 Seconds = FMath::CeilToInt32(Match.GetRemainingSeconds());
		Label(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60), Center, 28.f, 28, Seconds <= 60 ? Red : HudInk, true);
	}

	const int32 Total = UIVMatchConfig::Get(this).TerminalCount;
	FString Objective;
	if (Own.GetTeam() == EIVTeam::Teacher)
	{
		Objective = Match.GetPhase() == EIVMatchPhase::Preparing ? TEXT("You can move in a few seconds") : TEXT("Catch students and seat them in the red chairs");
	}
	else
	{
		Objective = Match.GetPhase() == EIVMatchPhase::ExitPowered ? TEXT("Get out through an exit") : TEXT("Listen for humming computers and hack them");
	}
	Label(FString::Printf(TEXT("Computers %d/%d    Escaped %d"), Match.GetTerminalsCompleted(), Total, Match.GetEscapedCount()), Center, 70.f, 15, HudInk, true);
	Label(Objective, Center, 96.f, 14, HudAccent, true);
	Label(TEXT("Esc / F10: menu"), ViewWidth - 180.f, 24.f, 13, HudMuted);
}

void AIVMatchHUD::DrawPlayers(const AIVGameState& Match, const AIVPlayerState& Own)
{
	float Y = 150.f;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State || State->GetTeam() != EIVTeam::Student)
		{
			continue;
		}
		const EIVStudentState StudentState = State->GetStudentState();
		Panel(24.f, Y, 300.f, 66.f);
		Box(24.f, Y, 5.f, 66.f, StateColor(StudentState));
		Label(State->GetPlayerName() + (State == &Own ? TEXT(" (you)") : TEXT("")), 42.f, Y + 6.f, 16, HudInk);
		Label(FString::Printf(TEXT("%s - %s"), RoleText(*State), StateText(StudentState)), 42.f, Y + 32.f, 13, StateColor(StudentState));
		if (const AIVStudentCharacter* Student = State->GetPawn<AIVStudentCharacter>())
		{
			if (StudentState == EIVStudentState::Detained)
			{
				Bar(42.f, Y + 55.f, 270.f, 6.f, Student->GetStatus()->GetDetentionProgress(), Red);
			}
			else if (StudentState == EIVStudentState::Downed)
			{
				Bar(42.f, Y + 55.f, 270.f, 6.f, Student->GetHealTarget()->GetProgress(), HudReadyInk);
			}
		}
		Y += 76.f;
	}
}

void AIVMatchHUD::DrawPassword(const AIVPlayerState& Own)
{
	const TArray<int32>& Digits = Own.GetRevealedDigits();
	constexpr float Cell = 52.f;
	const float Left = ViewWidth - 24.f - Digits.Num() * (Cell + 8.f);
	Label(TEXT("EXIT PASSWORD"), Left, 64.f, 13, HudMuted);
	for (int32 Index = 0; Index < Digits.Num(); ++Index)
	{
		const bool bKnown = Digits[Index] != INDEX_NONE;
		const float X = Left + Index * (Cell + 8.f);
		Panel(X, 88.f, Cell, 64.f);
		Label(bKnown ? FString::FromInt(Digits[Index]) : FString(TEXT("_")), X + Cell * 0.5f, 96.f, 30, bKnown ? HudAccent : HudMuted, true);
	}
}

void AIVMatchHUD::DrawNoise(const AIVStudentCharacter& Student)
{
	const float Ratio = Student.GetNoise()->GetNoiseRatio();
	Label(TEXT("NOISE  (running is loud, Ctrl to sneak)"), 24.f, 990.f, 13, HudMuted);
	Bar(24.f, 1016.f, 300.f, 16.f, Ratio, Ratio > 0.75f ? Red : Ratio > 0.4f ? Orange : HudReadyInk);
}

void AIVMatchHUD::DrawAbilities(const AIVCharacterBase& Character)
{
	const TCHAR* Keys[] = { TEXT("Q"), TEXT("F") };
	const TArray<TSubclassOf<UIVAbility>>& Classes = Character.GetAbilities()->GetAbilityClasses();
	const int32 Count = FMath::Min(Classes.Num(), static_cast<int32>(UE_ARRAY_COUNT(Keys)));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (!Classes[Index])
		{
			continue;
		}
		const float X = ViewWidth - 24.f - (Count - Index) * 170.f;
		const float Remaining = Character.GetAbilities()->GetCooldownRemaining(Index);
		Panel(X, 970.f, 160.f, 72.f);
		Label(FString::Printf(TEXT("%s  %s"), Keys[Index], *Classes[Index].GetDefaultObject()->DisplayName.ToString()), X + 80.f, 978.f, 15, Remaining > 0.f ? HudMuted : HudInk, true);
		Label(Remaining > 0.f ? FString::Printf(TEXT("%d s"), FMath::CeilToInt32(Remaining)) : FString(TEXT("READY")), X + 80.f, 1008.f, 16, Remaining > 0.f ? HudMuted : HudReadyInk, true);
	}
	if (Character.IsA<AIVTeacherCharacter>())
	{
		Label(TEXT("Left click: attack"), 24.f, 1010.f, 15, HudMuted);
	}
}

void AIVMatchHUD::DrawInteraction(const AIVCharacterBase& Character)
{
	const UIVInteractionComponent* Interaction = Character.GetInteraction();
	const UIVInteractableComponent* Active = Interaction->GetActiveTarget();
	const UIVInteractableComponent* Target = Active ? Active : Interaction->FindBestTarget();
	if (!Target)
	{
		return;
	}
	const float Center = ViewWidth * 0.5f;
	Label(DescribeTarget(*Target->GetOwner(), Character.IsA<AIVTeacherCharacter>()), Center, 860.f, 20, HudInk, true);
	const float Progress = Target->GetProgress();
	if (Active || Progress > 0.f)
	{
		Bar(Center - 200.f, 900.f, 400.f, 14.f, Progress, Active ? HudAccent : HudMuted);
	}
}

// ---------------------------------------------------------------- 校准与心跳

void AIVMatchHUD::DrawCalibration(const AIVStudentCharacter& Student)
{
	const UIVCalibrationComponent* Calibration = Student.GetCalibration();
	const float Center = ViewWidth * 0.5f;
	constexpr float Width = 520.f;
	constexpr float Y = 640.f;
	const float Left = Center - Width * 0.5f;
	if (Calibration->IsActive())
	{
		const float ZoneWidth = Calibration->GetZoneSize() * Width;
		const float ZoneLeft = Left + Calibration->GetZoneStart() * Width;
		const float PerfectWidth = ZoneWidth * UIVCalibrationComponent::PerfectRatio;
		Panel(Left - 6.f, Y - 6.f, Width + 12.f, 46.f);
		Box(ZoneLeft, Y, ZoneWidth, 34.f, Blue);
		Box(ZoneLeft + (ZoneWidth - PerfectWidth) * 0.5f, Y, PerfectWidth, 34.f, HudReadyInk);
		Box(Left + Calibration->GetPointer() * Width - 3.f, Y - 10.f, 6.f, 54.f, HudInk);
		Label(TEXT("Press SPACE in the coloured zone"), Center, Y - 48.f, 20, HudInk, true);
		return;
	}
	constexpr double FlashSeconds = 0.8;
	if (GetWorld()->GetTimeSeconds() - Calibration->GetLastResultTime() < FlashSeconds)
	{
		switch (Calibration->GetLastResult())
		{
		case EIVCalibrationResult::Perfect: Label(TEXT("PERFECT  +2%"), Center, Y, 26, HudReadyInk, true); break;
		case EIVCalibrationResult::Normal: Label(TEXT("GOOD"), Center, Y, 24, Blue, true); break;
		case EIVCalibrationResult::Failed: Label(TEXT("MISSED - the teacher heard it"), Center, Y, 24, Red, true); break;
		default: break;
		}
	}
}

void AIVMatchHUD::DrawHeartbeat(const AIVStudentCharacter& Student)
{
	TActorIterator<AIVTeacherCharacter> Teacher(GetWorld());
	const float Radius = UIVMatchConfig::Get(this).HeartbeatRadius;
	const float Distance = Teacher ? Student.GetDistanceTo(*Teacher) : Radius;
	const double Now = GetWorld()->GetTimeSeconds();
	const float Closeness = 1.f - FMath::Clamp(Distance / Radius, 0.f, 1.f);
	if (Closeness > 0.f && Now >= NextHeartbeat)
	{
		LastHeartbeat = Now;
		NextHeartbeat = Now + FMath::Lerp(1.2f, 0.4f, Closeness);
		IVFeedback::Play2D(this, TEXT("Heartbeat"), FMath::Lerp(0.25f, 1.f, Closeness));
	}
	// 画面边缘同步变红，照顾静音的玩家
	const float Pulse = FMath::Clamp(1.f - static_cast<float>(Now - LastHeartbeat) / 0.4f, 0.f, 1.f) * Closeness;
	if (Pulse > 0.f)
	{
		const FLinearColor Edge(0.6f, 0.f, 0.f, 0.5f * Pulse);
		constexpr float Thickness = 36.f;
		Box(0.f, 0.f, ViewWidth, Thickness, Edge);
		Box(0.f, 1080.f - Thickness, ViewWidth, Thickness, Edge);
		Box(0.f, Thickness, Thickness, 1080.f - Thickness * 2.f, Edge);
		Box(ViewWidth - Thickness, Thickness, Thickness, 1080.f - Thickness * 2.f, Edge);
	}
}

// ---------------------------------------------------------------- 场景标记

void AIVMatchHUD::DrawTeacherMarkers()
{
	for (const AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		if (Terminal->IsEnabledForMatch() && !Terminal->IsCompleted())
		{
			Marker(Terminal->GetActorLocation() + FVector(0.0, 0.0, 200.0), TEXT("PC"), Blue);
		}
	}
	const AIVPlayerController* Controller = Cast<AIVPlayerController>(PlayerOwner);
	if (!Controller)
	{
		return;
	}
	for (const FIVRevealMarker& Reveal : Controller->GetRevealMarkers())
	{
		if (Reveal.EndTime <= GetWorld()->GetTimeSeconds())
		{
			continue;
		}
		const TCHAR* Reason = TEXT("! Noise");
		switch (Reveal.Reason)
		{
		case EIVRevealReason::CalibrationFailed: Reason = TEXT("! Computer error"); break;
		case EIVRevealReason::WrongPassword: Reason = TEXT("! Wrong password"); break;
		case EIVRevealReason::RollCall: Reason = TEXT("! Student"); break;
		default: break;
		}
		Marker(Reveal.Location, Reason, Red);
	}
}

void AIVMatchHUD::DrawSharedMarkers(const AIVGameState& Match, bool bTeacher)
{
	if (Match.GetPhase() == EIVMatchPhase::ExitPowered)
	{
		for (const AIVExitDoor* Door : TActorRange<AIVExitDoor>(GetWorld()))
		{
			Marker(Door->GetActorLocation() + FVector(0.0, 0.0, 200.0), Door->IsOpen() ? TEXT("EXIT - OPEN") : TEXT("EXIT"), HudReadyInk);
		}
	}
	if (bTeacher)
	{
		return;
	}
	for (const AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
	{
		if (Vent->IsOpen())
		{
			Marker(Vent->GetActorLocation() + FVector(0.0, 0.0, 100.0), TEXT("VENT"), Orange);
		}
	}
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		const EIVStudentState State = Student->GetStatus()->GetState();
		if (Student == PlayerOwner->GetPawn() || IV::IsFinalState(State))
		{
			continue;
		}
		const FString Name = Student->GetPlayerState() ? Student->GetPlayerState()->GetPlayerName() : FString();
		const bool bNeedsHelp = !IV::IsActiveState(State);
		Marker(Student->GetActorLocation() + FVector(0.0, 0.0, 120.0), bNeedsHelp ? TEXT("HELP ") + Name : Name, bNeedsHelp ? Red : HudMuted);
	}
}

// ---------------------------------------------------------------- 结算

void AIVMatchHUD::DrawResult(const AIVGameState& Match, const AIVPlayerState& Own)
{
	Box(0.f, 0.f, ViewWidth, 1080.f, FLinearColor(0.f, 0.f, 0.f, 0.6f));
	const float Center = ViewWidth * 0.5f;
	const float Left = Center - 560.f;
	Panel(Left, 180.f, 1120.f, 660.f);
	Panel(Left + 8.f, 188.f, 1104.f, 644.f);

	const EIVMatchResult Result = Match.GetResult();
	const TCHAR* Title = TEXT("MATCH CANCELLED");
	switch (Result)
	{
	case EIVMatchResult::TeacherPerfect: Title = TEXT("TOTAL VICTORY FOR THE TEACHER"); break;
	case EIVMatchResult::TeacherWin: Title = TEXT("THE TEACHER WINS"); break;
	case EIVMatchResult::StudentWin: Title = TEXT("THE STUDENTS WIN"); break;
	case EIVMatchResult::StudentPerfect: Title = TEXT("EVERY STUDENT ESCAPED"); break;
	default: break;
	}
	Label(Title, Center, 210.f, 38, HudAccent, true);
	if (Result == EIVMatchResult::Aborted)
	{
		Label(TEXT("The teacher left the match."), Center, 280.f, 18, HudInk, true);
	}
	else if (Result != EIVMatchResult::None)
	{
		const bool bStudentsWon = Result == EIVMatchResult::StudentWin || Result == EIVMatchResult::StudentPerfect;
		const bool bWon = bStudentsWon == (Own.GetTeam() == EIVTeam::Student);
		Label(bWon ? TEXT("You won") : TEXT("You lost"), Center, 280.f, 22, bWon ? HudReadyInk : Red, true);
	}

	const TCHAR* Headers[] = { TEXT("Player"), TEXT("Role"), TEXT("Result"), TEXT("Computers"), TEXT("Rescues"), TEXT("Hits"), TEXT("Detentions") };
	const float Columns[] = { 40.f, 290.f, 480.f, 640.f, 770.f, 880.f, 970.f };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Headers); ++Index)
	{
		Label(Headers[Index], Left + Columns[Index], 350.f, 14, HudMuted);
	}
	float Y = 390.f;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State || State->GetTeam() == EIVTeam::None)
		{
			continue;
		}
		const bool bTeacher = State->GetTeam() == EIVTeam::Teacher;
		const FIVPlayerStats& Stats = State->GetStats();
		const auto Number = [](bool bApplies, int32 Value) { return bApplies ? FString::FromInt(Value) : FString(TEXT("-")); };
		const FString Values[] = { State->GetPlayerName(), RoleText(*State), bTeacher ? TEXT("-") : StateText(State->GetStudentState()),
			Number(!bTeacher, Stats.TerminalsCompleted), Number(!bTeacher, Stats.Rescues), Number(bTeacher, Stats.Hits), Number(bTeacher, Stats.Detentions) };
		if (State == &Own)
		{
			Box(Left + 24.f, Y - 8.f, 1072.f, 46.f, FLinearColor(1.f, 1.f, 1.f, 0.06f));
		}
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Values); ++Index)
		{
			Label(Values[Index], Left + Columns[Index], Y, 17, Index == 2 && !bTeacher ? StateColor(State->GetStudentState()) : HudInk);
		}
		Y += 56.f;
	}
	Label(TEXT("Returning to the lobby..."), Center, 790.f, 16, HudMuted, true);
}

// ---------------------------------------------------------------- 绘制工具

void AIVMatchHUD::Label(const FString& Text, float X, float Y, int32 Size, const FLinearColor& Color, bool bCenter)
{
	const FSlateFontInfo Font(TextFont, FMath::Max(7.f, Size * Scale), TEXT("Bold"));
	FCanvasTextItem Item(FVector2D(X * Scale, Y * Scale), FText::FromString(Text), Font, Color);
	Item.bCentreX = bCenter;
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::Box(float X, float Y, float Width, float Height, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(X * Scale, Y * Scale), FVector2D(Width * Scale, Height * Scale), Color);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::Panel(float X, float Y, float Width, float Height)
{
	constexpr float Edge = 2.f;
	Box(X, Y, Width, Height, PanelColor);
	Box(X, Y, Width, Edge, HudTrim);
	Box(X, Y + Height - Edge, Width, Edge, HudTrim);
	Box(X, Y + Edge, Edge, Height - Edge * 2.f, HudTrim);
	Box(X + Width - Edge, Y + Edge, Edge, Height - Edge * 2.f, HudTrim);
}

void AIVMatchHUD::Bar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color)
{
	Box(X, Y, Width, Height, TrackColor);
	Box(X, Y, Width * FMath::Clamp(Ratio, 0.f, 1.f), Height, Color);
}

void AIVMatchHUD::Marker(const FVector& Location, const FString& Text, const FLinearColor& Color)
{
	const FVector Screen = Project(Location);
	if (Screen.Z <= 0.0 || !PlayerOwner->PlayerCameraManager)
	{
		return;	// 在镜头后面
	}
	const double Meters = FVector::Dist(Location, PlayerOwner->PlayerCameraManager->GetCameraLocation()) / 100.0;
	Label(FString::Printf(TEXT("%s  %dm"), *Text, FMath::RoundToInt32(Meters)), Screen.X / Scale, Screen.Y / Scale, 15, Color, true);
}
