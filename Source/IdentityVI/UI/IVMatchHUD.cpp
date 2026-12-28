#include "UI/IVMatchHUD.h"

#include "Abilities/IVAbility.h"
#include "CanvasItem.h"
#include "Characters/IVEffectsComponent.h"
#include "Characters/IVFootprints.h"
#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVAbilityComponent.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/MeshComponent.h"
#include "Core/IVFeedback.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Core/IVSettings.h"
#include "Data/IVMatchConfig.h"
#include "Data/IVStudentRoleData.h"
#include "Engine/Canvas.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVDetentionChair.h"
#include "Interactables/IVExitDoor.h"
#include "Interactables/IVProps.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SlateRenderer.h"
#include "UI/IVUIKit.h"

namespace
{
	using IVUI::Coral;
	using IVUI::Lamp;
	using IVUI::Mint;
	using IVUI::Muted;
	const FLinearColor Cream = IVUI::TextColor;
	const FLinearColor Track(0.05f, 0.08f, 0.17f, 0.9f);
	const FLinearColor BrightSky(0.20f, 0.56f, 1.f, 1.f);

	FLinearColor Fade(const FLinearColor& Color, float Alpha) { return FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha); }

	struct FStateLook
	{
		const TCHAR* Text;
		const TCHAR* Icon;
		FLinearColor Color;
	};

	FStateLook GetStateLook(EIVStudentState State)
	{
		switch (State)
		{
		case EIVStudentState::Healthy: return { TEXT("Fine"), TEXT("IconHeart"), Mint };
		case EIVStudentState::Warned: return { TEXT("Warned"), TEXT("IconWarning"), Lamp };
		case EIVStudentState::Downed: return { TEXT("Down"), TEXT("IconDown"), Coral };
		case EIVStudentState::Carried: return { TEXT("Caught"), TEXT("IconGrab"), Coral };
		case EIVStudentState::Detained: return { TEXT("Detention"), TEXT("IconChair"), Coral };
		case EIVStudentState::Escaped: return { TEXT("Escaped"), TEXT("IconExit"), Mint };
		default: return { TEXT("Out"), TEXT("IconCross"), Muted };
		}
	}

	const IVUI::FRoleLook& GetLook(const AIVPlayerState& State) { return IVUI::GetRole(State.GetTeam(), State.GetStudentRole()); }

	/** 交互提示：图标 + 说明 + 按键，bHold 决定按键旁边写"按住"还是"按下"。 */
	struct FPrompt
	{
		const TCHAR* Icon;
		FString Text;
		bool bHold = true;
		const TCHAR* Key = TEXT("E");
	};

	FPrompt DescribeTarget(const AActor& Target, bool bTeacher, bool bLastStudent)
	{
		if (Target.IsA<AIVComputerTerminal>())
		{
			return { TEXT("IconComputer"), TEXT("Hack the computer"), true, TEXT("Left click") };
		}
		if (const AIVExitDoor* Door = Cast<AIVExitDoor>(&Target))
		{
			return { TEXT("IconLock"), FString::Printf(TEXT("Stay here and type digit %d of the password"), Door->GetCorrectDigits() + 1), true, TEXT("Left click") };
		}
		if (Target.IsA<AIVDetentionChair>())
		{
			return bTeacher ? FPrompt{ TEXT("IconChair"), TEXT("Put the student in detention"), false } : FPrompt{ TEXT("IconHelp"), TEXT("Rescue your teammate") };
		}
		if (const AIVBookCart* Cart = Cast<AIVBookCart>(&Target))
		{
			return bTeacher ? FPrompt{ TEXT("IconCart"), TEXT("Kick the shelf away"), false }
				: Cart->GetCartState() == EIVCartState::Standing ? FPrompt{ TEXT("IconCart"), TEXT("Push the shelf over"), false, TEXT("Space") } : FPrompt{ TEXT("IconJump"), TEXT("Climb over"), false, TEXT("Space") };
		}
		if (Target.IsA<AIVVaultPoint>())
		{
			return { TEXT("IconJump"), TEXT("Climb over"), false, bTeacher ? TEXT("E") : TEXT("Space") };
		}
		if (Target.IsA<AIVVent>())
		{
			return { TEXT("IconVent"), bTeacher ? TEXT("Shut the vent") : TEXT("Escape through the vent"), bTeacher };
		}
		if (const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(&Target))
		{
			return bTeacher ? bLastStudent ? FPrompt{ TEXT("IconRuler"), TEXT("Final lesson"), false } : FPrompt{ TEXT("IconGrab"), TEXT("Pick up the student"), false }
				: Student->GetStatus()->GetState() == EIVStudentState::Downed ? FPrompt{ TEXT("IconHelp"), TEXT("Help them up") } : FPrompt{ TEXT("IconHeart"), TEXT("Heal your teammate") };
		}
		return { TEXT("IconQuestion"), TEXT("Interact") };
	}

	/** 队友正在做什么；没有在互动则为空。 */
	FString DescribeActivity(const AIVStudentCharacter& Student)
	{
		const UIVInteractableComponent* Target = Student.GetInteraction()->GetActiveTarget();
		const AActor* Actor = Target ? Target->GetOwner() : nullptr;
		if (!Actor)
		{
			return FString();
		}
		if (Actor->IsA<AIVComputerTerminal>())
		{
			return FString::Printf(TEXT("Hacking %d%%"), FMath::RoundToInt32(Target->GetProgress() * 100.f));
		}
		return Actor->IsA<AIVExitDoor>() ? TEXT("Opening the exit") : Actor->IsA<AIVDetentionChair>() ? TEXT("Rescuing") : Actor->IsA<AIVStudentCharacter>() ? TEXT("Helping") : FString();
	}
}

void AIVMatchHUD::BeginPlay()
{
	Super::BeginPlay();
	HighlightMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/IVI/UI/M_Highlight.M_Highlight"));
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		UIVSettings::Get().StartMap(GetWorld(), TEXT("Night"), 0.8f);
	}
	if (UMaterialInterface* Outline = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/IVI/UI/M_Outline.M_Outline")))
	{
		// 不能挂在 HUD 上：HUD 是隐藏的，引擎会跳过隐藏物件上的后处理
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		OutlineEffect = GetWorld()->SpawnActor<APostProcessVolume>(Params);
		OutlineEffect->bUnbound = true;
		OutlineEffect->Settings.AddBlendable(Outline, 1.f);
	}
	CollectMap();
}

void AIVMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HighlightTarget(nullptr);
	UpdateChairs(nullptr);
	Super::EndPlay(EndPlayReason);
}

void AIVMatchHUD::DrawHUD()
{
	Super::DrawHUD();
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const AIVPlayerState* Own = PlayerOwner ? PlayerOwner->GetPlayerState<AIVPlayerState>() : nullptr;
	if (!Match || !Own || !Canvas || Canvas->ClipY < 1.f || !IVUI::Font())
	{
		return;
	}
	Scale = Canvas->ClipY / 1080.f;
	ViewWidth = Canvas->ClipX / Scale;
	Now = GetWorld()->GetTimeSeconds();
	Opacity = 1.f;

	if (Match->GetPhase() == EIVMatchPhase::WaitingForPlayers)
	{
		DrawWaiting();
		return;
	}
	DetectEvents(*Match, *Own);
	if (Match->GetPhase() == EIVMatchPhase::Finished)
	{
		HighlightTarget(nullptr);
		UpdateChairs(nullptr);
		UpdateComputers(nullptr, false);
		DrawResult(*Match, *Own);
		return;
	}

	const bool bTeacher = Own->GetTeam() == EIVTeam::Teacher;
	const AIVCharacterBase* Character = PlayerOwner->GetPawn<AIVCharacterBase>();
	const AIVStudentCharacter* Student = Cast<AIVStudentCharacter>(Character);
	const bool bSpectating = !bTeacher && IV::IsFinalState(Own->GetStudentState());
	if (DrawIntro(*Match, *Own, Character))
	{
		return;
	}
	if (DrawFinisher(*Match) || DrawCollapse(Student))
	{
		HighlightTarget(nullptr);
		UpdateChairs(nullptr);
		UpdateComputers(nullptr, false);
		return;
	}

	DrawScreenEffects(bSpectating ? nullptr : Student);
	UpdateComputers(PlayerOwner->GetViewTarget(), bTeacher);
	if (bTeacher)
	{
		if (!Footprints)
		{
			FActorSpawnParameters Params;
			Params.ObjectFlags |= RF_Transient;
			Footprints = GetWorld()->SpawnActor<AIVFootprints>(Params);
		}
		UpdateChairs(Cast<AIVTeacherCharacter>(Character));
		DrawTeacherMarkers();
		Disc(ViewWidth * 0.5f, 540.f, 5.f, Fade(IVUI::Night, 0.6f));
		Disc(ViewWidth * 0.5f, 540.f, 3.f, Cream);
		if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(Character))
		{
			DrawCharge(*Teacher);
		}
	}
	else
	{
		if (Student && !bSpectating)
		{
			DrawEscapeMarkers(*Student);
		}
	}
	DrawSharedMarkers(*Match, bTeacher);
	DrawSlowed(bSpectating ? nullptr : Student);
	DrawTopBar(*Match, *Own);
	DrawPing();
	DrawPlayers(*Match, *Own);
	if (!bTeacher)
	{
		DrawPassword(*Own);
	}
	if (bSpectating)
	{
		HighlightTarget(nullptr);
		DrawSpectating(*Own);
	}
	else if (Character)
	{
		DrawAbilities(*Character);
		DrawInteraction(*Character, *Own);
		DrawAim(*Character);
	}
	if (Student && !bSpectating)
	{
		DrawNoise(*Student);
		DrawCalibration(*Student);
		DrawCaught(*Student);
	}
	DrawToasts();
	DrawMap(*Match, bTeacher);	// 放大时要盖在其他东西上面
}

// ---------------------------------------------------------------- 事件 → 提示、闪光与音效

void AIVMatchHUD::DetectEvents(const AIVGameState& Match, const AIVPlayerState& Own)
{
	const bool bTeacher = Own.GetTeam() == EIVTeam::Teacher;
	if (Match.GetTerminalsCompleted() > SeenTerminals)
	{
		AddToast(bTeacher ? TEXT("A computer has been hacked") : TEXT("Password digit found!"), TEXT("IconComputer"), bTeacher ? Coral : BrightSky);
		IVFeedback::Play2D(this, TEXT("Digit"));
	}
	SeenTerminals = Match.GetTerminalsCompleted();

	const TArray<int32>& Digits = Own.GetRevealedDigits();
	if (SeenDigits.Num() != Digits.Num())
	{
		SeenDigits = Digits;
	}
	for (int32 Index = 0; Index < FMath::Min<int32>(Digits.Num(), UE_ARRAY_COUNT(DigitTime)); ++Index)
	{
		if (Digits[Index] != SeenDigits[Index])
		{
			SeenDigits[Index] = Digits[Index];
			DigitTime[Index] = Now;
		}
	}

	if (Match.GetEscapedCount() > SeenEscaped)
	{
		AddToast(TEXT("A student escaped"), TEXT("IconExit"), bTeacher ? Coral : Mint);
	}
	SeenEscaped = Match.GetEscapedCount();

	if (Match.GetPhase() != SeenPhase)
	{
		SeenPhase = Match.GetPhase();
		PhaseTime = Now;
		if (SeenPhase == EIVMatchPhase::ExitPowered)
		{
			AddToast(bTeacher ? TEXT("The bell rings! Guard the exits, you are faster") : TEXT("The bell rings! Get to an exit"), TEXT("IconBell"), Lamp, true);
			IVFeedback::Play2D(this, TEXT("Bell"));
			Flash(Lamp);
		}
		else if (SeenPhase == EIVMatchPhase::Finished)
		{
			Toasts.Reset();
			const bool bStudentsWon = Match.GetResult() == EIVMatchResult::StudentWin || Match.GetResult() == EIVMatchResult::StudentPerfect;
			IVFeedback::Play2D(this, bStudentsWon != bTeacher ? TEXT("Win") : TEXT("Lose"));
		}
	}

	// 学生先能动，老师晚一点
	const UIVMatchConfig& Config = UIVMatchConfig::Get(this);
	const float Intro = Match.GetIntroTime();
	const auto Passed = [&](float Seconds) { return SeenIntro >= 0.f && SeenIntro < Seconds && Intro >= Seconds; };
	if (Passed(Config.TeacherIntroSeconds))
	{
		AddToast(bTeacher ? TEXT("Class is over. Go and find them!") : TEXT("The teacher is moving!"), TEXT("IconEye"), Lamp, true);
	}
	else if (!bTeacher && Passed(Config.StudentIntroSeconds))
	{
		AddToast(TEXT("Run! The teacher is still inside"), TEXT("IconExit"), Mint, true);
	}
	SeenIntro = Intro;

	if (Own.GetStudentState() != SeenState)
	{
		const EIVStudentState Before = SeenState;
		SeenState = Own.GetStudentState();
		switch (SeenState)
		{
		case EIVStudentState::Warned:
			if (Before == EIVStudentState::Healthy)
			{
				AddToast(TEXT("Warned! One more hit and you are down"), TEXT("IconWarning"), Coral);
				Flash(Coral);
			}
			break;
		case EIVStudentState::Healthy:
			AddToast(TEXT("Good as new"), TEXT("IconHeart"), Mint);
			break;
		case EIVStudentState::Downed:
			AddToast(TEXT("You are down. Stay still to recover until a teammate comes"), TEXT("IconDown"), Coral);
			Flash(Coral);
			break;
		case EIVStudentState::Carried:
			AddToast(TEXT("Caught! Tap A and D to break free"), TEXT("IconGrab"), Coral);
			break;
		case EIVStudentState::Detained:
			AddToast(TEXT("Detention. Hope that a teammate is near"), TEXT("IconChair"), Coral);
			break;
		default:
			break;
		}
	}

	if (Match.GetLastStudent() && !bSeenLastStand)
	{
		bSeenLastStand = true;
		const bool bSelf = PlayerOwner->GetPawn() == Match.GetLastStudent();
		AddToast(bTeacher ? TEXT("That was the last student. Give the final lesson!") : bSelf ? TEXT("Nobody is left to help you") : TEXT("Only one student is left, and down"), bTeacher ? TEXT("IconRuler") : TEXT("IconDown"), bTeacher ? Lamp : Coral, true);
	}

	if (Own.GetStats().Hits > SeenHits)
	{
		AddToast(TEXT("Hit!"), TEXT("IconRuler"), Lamp);
	}
	SeenHits = Own.GetStats().Hits;

	// 最后十秒的滴答声
	const int32 Second = FMath::CeilToInt32(Match.GetRemainingSeconds());
	if (Match.IsPlayPhase() && Second != SeenSecond && Second > 0 && Second <= 10)
	{
		IVFeedback::Play2D(this, TEXT("Tick"), 0.6f);
	}
	SeenSecond = Second;

	bool bVentOpen = false;
	for (const AIVVent* Vent : TActorRange<AIVVent>(GetWorld()))
	{
		bVentOpen |= Vent->IsOpen();
	}
	if (bVentOpen && !bSeenVent)	// 只说开了，位置要自己找
	{
		AddToast(TEXT("A vent has opened somewhere"), TEXT("IconVent"), Lamp);
	}
	bSeenVent = bVentOpen;
}

void AIVMatchHUD::HighlightTarget(const UIVInteractableComponent* Target)
{
	AActor* Actor = Target ? Target->GetOwner() : nullptr;
	if (Highlighted.Get() == Actor)
	{
		return;
	}
	for (const TWeakObjectPtr<UMeshComponent>& Mesh : HighlightedMeshes)
	{
		if (Mesh.IsValid())
		{
			Mesh->SetOverlayMaterial(nullptr);
		}
	}
	HighlightedMeshes.Reset();
	Highlighted = Actor;
	if (!Actor || !HighlightMaterial)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> Meshes(Actor);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsVisible() && !Mesh->bHiddenInGame && !Mesh->ComponentHasTag(UIVEffectsComponent::MeshTag))
		{
			Mesh->SetOverlayMaterial(HighlightMaterial);
			HighlightedMeshes.Add(Mesh);
		}
	}
}

void AIVMatchHUD::UpdateChairs(const AIVTeacherCharacter* Teacher)
{
	const auto SetGlow = [](const AIVDetentionChair& Chair, UMaterialInterface* Material)
	{
		TInlineComponentArray<UMeshComponent*> Meshes(&Chair);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (Mesh->IsVisible() && !Mesh->bHiddenInGame)
			{
				Mesh->SetOverlayMaterial(Material);
			}
		}
	};
	TArray<TWeakObjectPtr<AIVDetentionChair>> Free;
	if (Teacher && Teacher->GetCarriedStudent())
	{
		for (AIVDetentionChair* Chair : TActorRange<AIVDetentionChair>(GetWorld()))
		{
			if (Chair->IsFree())
			{
				Free.Add(Chair);
			}
		}
		Free.Sort([Teacher](const TWeakObjectPtr<AIVDetentionChair>& A, const TWeakObjectPtr<AIVDetentionChair>& B) { return Teacher->GetSquaredDistanceTo(A.Get()) < Teacher->GetSquaredDistanceTo(B.Get()); });
	}
	for (const TWeakObjectPtr<AIVDetentionChair>& Chair : GlowingChairs)
	{
		if (Chair.IsValid() && !Free.Contains(Chair))
		{
			SetGlow(*Chair, nullptr);
		}
	}
	GlowingChairs = Free;
	if (Free.IsEmpty())
	{
		return;
	}
	if (!NearChairGlow)
	{
		if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/IVI/UI/M_ChairGlow.M_ChairGlow")))
		{
			NearChairGlow = UMaterialInstanceDynamic::Create(Base, this);
			NearChairGlow->SetVectorParameterValue(TEXT("Color"), Lamp);
			FarChairGlow = UMaterialInstanceDynamic::Create(Base, this);
			FarChairGlow->SetVectorParameterValue(TEXT("Color"), Coral);
		}
	}
	for (int32 Index = 0; Index < Free.Num(); ++Index)
	{
		const bool bNearest = Index == 0;
		SetGlow(*Free[Index], bNearest ? NearChairGlow : FarChairGlow);
	}
}

void AIVMatchHUD::AddToast(const FString& Text, const TCHAR* IconName, const FLinearColor& Color, bool bBig)
{
	constexpr int32 MaxToasts = 3;
	Toasts.Add({ Text, IconName, Color, Now, bBig });
	if (Toasts.Num() > MaxToasts)
	{
		Toasts.RemoveAt(0);
	}
	IVFeedback::Play2D(this, TEXT("Pop"), 0.4f);
}

void AIVMatchHUD::DrawToasts()
{
	constexpr double ShowSeconds = 4.2;
	constexpr double SlideSeconds = 0.25;
	Toasts.RemoveAll([this](const FToast& Toast) { return Now - Toast.StartTime > ShowSeconds; });
	float Y = 196.f;
	for (const FToast& Toast : Toasts)
	{
		const double Age = Now - Toast.StartTime;
		const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(static_cast<float>(Age / SlideSeconds), 0.f, 1.f), 3.f);
		Opacity = In * FMath::Clamp(static_cast<float>((ShowSeconds - Age) / 0.5), 0.f, 1.f);
		const float Size = Toast.bBig ? 23.f : 16.f;
		const float Height = Toast.bBig ? 72.f : 50.f;
		const float Width = TextWidth(Toast.Text, Size) + Height * 1.5f;
		const float X = (ViewWidth - Width) * 0.5f;
		const float Top = Y - (1.f - In) * 26.f;
		Panel(X, Top, Width, Height, Height * 0.5f, Toast.Color);
		Disc(X + Height * 0.5f, Top + Height * 0.5f, Height * 0.36f, Toast.Color);
		Icon(Toast.Icon, X + Height * 0.5f, Top + Height * 0.5f, Height * 0.40f, IVUI::Ink);
		Label(Toast.Text, X + Height * 1.02f, Top + Height * 0.5f, Size, Cream);
		Y += Height + 10.f;
	}
	Opacity = 1.f;
}

// ---------------------------------------------------------------- 整个画面

void AIVMatchHUD::DrawWaiting()
{
	Picture(TEXT("Circle"), -400.f, -400.f, ViewWidth + 800.f, 1880.f, Fade(IVUI::Night, 0.80f));
	Picture(TEXT("Logo"), ViewWidth * 0.5f - 310.f, 330.f, 620.f, 232.5f, FLinearColor::White);
	const float Turn = static_cast<float>(FMath::Fmod(Now, 1.2) / 1.2);
	Ring(ViewWidth * 0.5f, 650.f, 26.f, Track);
	const float Angle = Turn * UE_TWO_PI;
	Disc(ViewWidth * 0.5f + FMath::Sin(Angle) * 23.5f, 650.f - FMath::Cos(Angle) * 23.5f, 6.f, Lamp);
	Label(TEXT("Waiting for everyone to arrive..."), ViewWidth * 0.5f, 720.f, 18.f, Cream, 0.5f);
}

void AIVMatchHUD::DrawScreenEffects(const AIVStudentCharacter* Student)
{
	const float FlashAlpha = FMath::Clamp(1.f - static_cast<float>(Now - FlashTime) / 0.8f, 0.f, 1.f);
	if (FlashAlpha > 0.f)
	{
		Picture(TEXT("Vignette"), 0.f, 0.f, ViewWidth, 1080.f, Fade(FlashColor, FlashAlpha * 0.75f));
	}
	if (!Student)
	{
		return;
	}
	if (!Student->GetStatus()->IsActive())
	{
		Picture(TEXT("Vignette"), 0.f, 0.f, ViewWidth, 1080.f, FLinearColor(0.05f, 0.002f, 0.01f, 0.85f));
	}

	TActorIterator<AIVTeacherCharacter> Teacher(GetWorld());
	const float Radius = UIVMatchConfig::Get(this).HeartbeatRadius;
	const float Distance = Teacher ? Student->GetDistanceTo(*Teacher) : Radius;
	const float Closeness = 1.f - FMath::Clamp(Distance / Radius, 0.f, 1.f);
	if (Closeness <= 0.f)
	{
		return;
	}
	if (Now >= NextHeartbeat)
	{
		LastHeartbeat = Now;
		NextHeartbeat = Now + FMath::Lerp(1.2f, 0.4f, Closeness);
		IVFeedback::Play2D(this, TEXT("Heartbeat"), FMath::Lerp(0.25f, 1.f, Closeness));
	}
	// 画面边缘同步变红，照顾静音的玩家
	const float Pulse = FMath::Clamp(1.f - static_cast<float>(Now - LastHeartbeat) / 0.45f, 0.f, 1.f);
	Picture(TEXT("Vignette"), 0.f, 0.f, ViewWidth, 1080.f, FLinearColor(0.75f, 0.01f, 0.01f, Closeness * (0.25f + 0.55f * Pulse)));
	Icon(TEXT("IconHeart"), ViewWidth * 0.5f, 1034.f, 30.f + 10.f * Pulse, Fade(Coral, FMath::Lerp(0.5f, 1.f, Closeness)));
}

bool AIVMatchHUD::DrawIntro(const AIVGameState& Match, const AIVPlayerState& Own, const AIVCharacterBase* Character)
{
	if (!Character)
	{
		// 角色还没同步过来，先盖住
		if (Match.GetPhase() == EIVMatchPhase::Preparing)
		{
			Block(-10.f, -10.f, ViewWidth + 20.f, 1100.f, FLinearColor::Black);
			return true;
		}
		return false;
	}
	if (!Character->IsInIntro())
	{
		return false;
	}
	// 上下黑边，加上开头的黑幕；老师的黑幕久一点
	const float ShowSeconds = Character->GetIntroSeconds();
	const float Dark = ShowSeconds * 0.10f;
	const float Age = Match.GetIntroTime() - Dark;
	const float Bars = 70.f * FMath::Clamp((ShowSeconds - Dark - Age) / 0.4f, 0.f, 1.f);
	Block(-10.f, -10.f, ViewWidth + 20.f, 10.f + Bars, FLinearColor::Black);
	Block(-10.f, 1080.f - Bars, ViewWidth + 20.f, 10.f + Bars, FLinearColor::Black);
	const float Cover = 1.f - FMath::Clamp(Age / 0.6f, 0.f, 1.f);
	if (Cover > 0.f)
	{
		Block(-10.f, -10.f, ViewWidth + 20.f, 1100.f, FLinearColor(0.f, 0.f, 0.f, Cover));
	}
	if (Age < 0.f)
	{
		return true;
	}
	// 角色卡：我是谁、要做什么
	const IVUI::FRoleLook& Look = GetLook(Own);
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Age / 0.5f, 0.f, 1.f), 3.f);
	Opacity = In * FMath::Clamp((ShowSeconds - Dark - Age) / 0.4f, 0.f, 1.f);
	const float Width = 760.f;
	const float X = 60.f;	// 放左下，不挡住角色
	const float Y = 795.f + (1.f - In) * 40.f;
	Panel(X, Y, Width, 190.f, 28.f, Look.Color);
	Portrait(Own, X + 100.f, Y + 92.f, 74.f, Look.Color);
	const bool bTeacher = Own.GetTeam() == EIVTeam::Teacher;
	Label(TEXT("Tonight you are"), X + 205.f, Y + 36.f, 14.f, Muted, 0.f, false);
	Label(FString(Look.Name).ToUpper(), X + 205.f, Y + 72.f, 28.f, Cream);
	Label(bTeacher ? FString(TEXT("Catch students and seat them in the red chairs")) : FString::Printf(TEXT("Hack any %d computers, then type the password at an exit"), UIVMatchConfig::Get(this).TerminalsNeeded), X + 205.f, Y + 113.f, 14.f, Lamp, 0.f, false);
	const float CapWidth = Key(TEXT("Q"), X + 205.f, Y + 152.f, 13.f);
	const float After = X + 205.f + CapWidth + 10.f;
	const float QWidth = Label(Look.AbilityQ, After, Y + 152.f, 12.f, Cream, 0.f, false);
	if (*Look.AbilityF)
	{
		const float FLeft = After + QWidth + 18.f;
		const float FKeyWidth = Key(TEXT("F"), FLeft, Y + 152.f, 13.f);
		Label(TEXT("No running!"), FLeft + FKeyWidth + 10.f, Y + 152.f, 12.f, Cream, 0.f, false);
	}
	Opacity = 1.f;
	return true;
}

void AIVMatchHUD::DrawBars(float Alpha)
{
	const float Height = 90.f * FMath::Clamp(Alpha, 0.f, 1.f);
	Block(-10.f, -10.f, ViewWidth + 20.f, 10.f + Height, FLinearColor::Black);
	Block(-10.f, 1080.f - Height, ViewWidth + 20.f, 10.f + Height, FLinearColor::Black);
}

bool AIVMatchHUD::DrawFinisher(const AIVGameState& Match)
{
	const float Time = Match.GetFinisherTime();
	if (Time < 0.f)
	{
		return false;
	}
	// 秒数和 Tools/Art/moves.py 的动作对准
	constexpr float HandHit = 4.15f;
	constexpr float HeadHit = 5.55f;
	struct FCue { float Seconds; const TCHAR* Sound; float Volume; };
	for (const FCue& Cue : { FCue{ 0.3f, TEXT("Heartbeat"), 1.f }, FCue{ 1.05f, TEXT("Perfect"), 0.35f }, FCue{ 1.68f, TEXT("Swing"), 0.7f }, FCue{ 2.8f, TEXT("Heartbeat"), 1.f }, FCue{ 3.5f, TEXT("Heartbeat"), 1.f },
		FCue{ 4.03f, TEXT("Swing"), 1.f }, FCue{ HandHit, TEXT("Hit"), 0.9f }, FCue{ 4.72f, TEXT("Swing"), 0.8f }, FCue{ 5.05f, TEXT("Swing"), 0.8f }, FCue{ 5.4f, TEXT("Swing"), 1.f }, FCue{ HeadHit, TEXT("Hit"), 1.2f }, FCue{ 6.48f, TEXT("Cart"), 0.6f } })
	{
		if (SeenFinisher < Cue.Seconds && Time >= Cue.Seconds)
		{
			IVFeedback::Play2D(this, Cue.Sound, Cue.Volume);
		}
	}
	SeenFinisher = Time;

	// 眼镜反光
	const float Glint = 1.f - FMath::Abs(Time - 1.2f) / 0.22f;
	const AIVTeacherCharacter* Teacher = Match.GetFinisher().Teacher;
	FVector2D At;
	if (Glint > 0.f && Teacher)
	{
		const FTransform Bone = Teacher->GetMesh()->GetSocketTransform(TEXT("head"));
		const FVector Glasses = Bone.GetLocation() + Bone.GetUnitAxis(EAxis::X) * 20.0 + Teacher->GetActorForwardVector() * 27.0 - Teacher->GetActorRightVector() * 9.0;
		if (PlayerOwner->ProjectWorldLocationToScreen(Glasses, At))
		{
			const float X = static_cast<float>(At.X) / Scale;
			const float Y = static_cast<float>(At.Y) / Scale;
			const FLinearColor Shine(1.f, 1.f, 1.f, Glint);
			Picture(TEXT("Glow"), X - 90.f, Y - 90.f, 180.f, 180.f, Fade(Shine, 0.7f));
			Block(X - 150.f * Glint, Y - 1.5f, 300.f * Glint, 3.f, Shine);
			Block(X - 1.5f, Y - 70.f * Glint, 3.f, 140.f * Glint, Shine);
		}
	}
	for (const float Hit : { HandHit, HeadHit })
	{
		const float Age = Time - Hit;
		if (Age >= 0.f && Age < 0.16f)
		{
			Block(-10.f, -10.f, ViewWidth + 20.f, 1100.f, FLinearColor(1.f, 0.95f, 0.85f, (Hit == HeadHit ? 0.75f : 0.45f) * (1.f - Age / 0.16f)));
		}
	}
	DrawBars(Time / 0.3f);
	return true;
}

bool AIVMatchHUD::DrawCollapse(const AIVStudentCharacter* Student)
{
	const float Time = Student ? Student->GetCollapseTime() : -1.f;
	const float Seconds = UIVMatchConfig::Get(this).ChairCollapseSeconds;
	if (Time < 0.f || Time >= Seconds)
	{
		return false;
	}
	DrawBars(FMath::Min(Time / 0.3f, 1.f));
	const float Cover = FMath::Clamp((Time - Seconds + 0.5f) / 0.45f, 0.f, 1.f);
	Block(-10.f, -10.f, ViewWidth + 20.f, 1100.f, FLinearColor(0.f, 0.f, 0.f, Cover));
	return true;
}

void AIVMatchHUD::DrawSpectating(const AIVPlayerState& Own)
{
	const bool bEscaped = Own.GetStudentState() == EIVStudentState::Escaped;
	const float Center = ViewWidth * 0.5f;
	Panel(Center - 270.f, 906.f, 540.f, 112.f, 26.f, bEscaped ? Mint : IVUI::LineColor);
	Icon(bEscaped ? TEXT("IconExit") : TEXT("IconEye"), Center - 218.f, 962.f, 44.f, bEscaped ? Mint : Muted);
	Label(bEscaped ? TEXT("You escaped!") : TEXT("You are out"), Center - 170.f, 940.f, 22.f, Cream);
	const float CapWidth = Key(TEXT("Left click"), Center - 170.f, 984.f, 12.f);
	Label(TEXT("Watch the next teammate"), Center - 170.f + CapWidth + 10.f, 984.f, 13.f, Muted, 0.f, false);
}

// ---------------------------------------------------------------- 常驻信息

void AIVMatchHUD::DrawTopBar(const AIVGameState& Match, const AIVPlayerState& Own)
{
	const bool bTeacher = Own.GetTeam() == EIVTeam::Teacher;
	const float Center = ViewWidth * 0.5f;
	constexpr float Y = 58.f;
	const int32 Total = UIVMatchConfig::Get(this).TerminalsNeeded;
	int32 Students = 0;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		Students += State && State->GetTeam() == EIVTeam::Student ? 1 : 0;
	}
	Students = FMath::Max(Students, Match.GetEscapedCount());

	const float LeftWidth = 34.f * Total + 34.f;
	const float RightWidth = FMath::Max(34.f * Students + 34.f, 110.f);
	Panel(Center - 85.f - LeftWidth, Y - 32.f, LeftWidth + 170.f + RightWidth, 64.f, 32.f, IVUI::LineColor);

	// 左边：要修的每台电脑一盏灯
	for (int32 Index = 0; Index < Total; ++Index)
	{
		const float X = Center - 85.f - LeftWidth + 38.f + 34.f * Index;
		const bool bDone = Index < Match.GetTerminalsCompleted();
		if (bDone)
		{
			Picture(TEXT("Glow"), X - 26.f, Y - 26.f, 52.f, 52.f, Fade(Mint, 0.45f));
		}
		Icon(TEXT("IconComputer"), X, Y, 24.f, bDone ? FMath::Lerp(Mint, FLinearColor::White, 0.25f) : FLinearColor(0.13f, 0.19f, 0.35f, 1.f));
	}
	// 右边：每个学生一扇门
	for (int32 Index = 0; Index < Students; ++Index)
	{
		const bool bOut = Index < Match.GetEscapedCount();
		Icon(TEXT("IconExit"), Center + 85.f + 30.f + 34.f * Index, Y, 24.f, bOut ? FMath::Lerp(Mint, FLinearColor::White, 0.25f) : FLinearColor(0.13f, 0.19f, 0.35f, 1.f));
	}
	// 中间：时间
	const int32 Seconds = FMath::CeilToInt32(Match.GetRemainingSeconds());
	const bool bHurry = Seconds <= 60;
	const float Beat = bHurry ? 1.f + 0.08f * FMath::Max(0.f, FMath::Cos(static_cast<float>(Match.GetRemainingSeconds()) * UE_TWO_PI)) : 1.f;
	Round(Center - 78.f, Y - 40.f, 156.f, 80.f, 24.f, bHurry ? Coral : Match.IsBellRinging() ? Lamp : IVUI::Raised);
	const FLinearColor TimeColor = !bHurry && Match.IsBellRinging() ? IVUI::Ink : Cream;
	Label(FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60), Center, Y, 30.f * Beat, TimeColor, 0.5f);

	// 目标：一句话
	FString Objective;
	const TCHAR* ObjectiveIcon = TEXT("IconComputer");
	if (bTeacher)
	{
		const AIVTeacherCharacter* Teacher = PlayerOwner->GetPawn<AIVTeacherCharacter>();
		const bool bCarrying = Teacher && Teacher->GetCarriedStudent();
		Objective = bCarrying ? TEXT("Take the student to a red chair") : TEXT("Catch students and seat them in the red chairs");
		ObjectiveIcon = TEXT("IconChair");
	}
	else if (Match.GetPhase() == EIVMatchPhase::ExitPowered)
	{
		Objective = TEXT("Get out through an exit");
		ObjectiveIcon = TEXT("IconExit");
	}
	else
	{
		Objective = FString::Printf(TEXT("Follow the blue outline and hack any computers  (%d of %d)"), Match.GetTerminalsCompleted(), Total);
	}
	const float TextSize = 14.f;
	const float Width = TextWidth(Objective, TextSize, false) + 66.f;
	Round(Center - Width * 0.5f, 110.f, Width, 36.f, 18.f, Fade(IVUI::Night, 0.70f));
	Icon(ObjectiveIcon, Center - Width * 0.5f + 24.f, 128.f, 17.f, Lamp);
	Label(Objective, Center - Width * 0.5f + 44.f, 128.f, TextSize, Cream, 0.f, false);
}

void AIVMatchHUD::DrawPing()
{
	const bool bHost = PlayerOwner->HasAuthority();	// 房主就是服务器，没有延迟
	const int32 Ping = bHost ? 0 : FMath::RoundToInt32(PlayerOwner->PlayerState->GetPingInMilliseconds());
	const FString Text = bHost ? FString(TEXT("Host")) : FString::Printf(TEXT("%d ms"), Ping);
	const FLinearColor Color = Ping < 80 ? Mint : Ping < 150 ? Lamp : Coral;
	constexpr float Y = 34.f;
	const float Width = FMath::Max(TextWidth(Text, 13.f) + 44.f, 92.f);
	const float Left = ViewWidth - 28.f - Width;
	Round(Left, Y - 15.f, Width, 30.f, 15.f, Fade(IVUI::Night, 0.75f));
	Disc(Left + 18.f, Y, 5.f, Color);
	Label(Text, Left + 31.f, Y, 13.f, Cream);

	const float MenuWidth = TextWidth(TEXT("Menu"), 12.f, false);
	Label(TEXT("Menu"), Left - 16.f, Y, 12.f, Muted, 1.f, false);
	const float EscWidth = TextWidth(TEXT("Esc"), 12.f) + 18.f;
	Key(TEXT("Esc"), Left - 16.f - MenuWidth - 10.f - EscWidth, Y, 12.f);
}

// ---------------------------------------------------------------- 挣脱、蓄力、瞄准

void AIVMatchHUD::DrawCaught(const AIVStudentCharacter& Student)
{
	const float Center = ViewWidth * 0.5f;
	const EIVStudentState State = Student.GetStatus()->GetState();
	if (State == EIVStudentState::Carried)
	{
		constexpr float Width = 520.f;
		constexpr float Y = 800.f;
		const float Left = Center - Width * 0.5f;
		Panel(Left, Y, Width, 132.f, 28.f, Lamp);
		// 两个键轮流按下，教人左右交替
		const bool bRight = FMath::Fmod(Now, 0.4) > 0.2;
		Key(TEXT("A"), Left + 28.f, Y + 66.f, 28.f, !bRight);
		Key(TEXT("D"), Left + 98.f, Y + 66.f, 28.f, bRight);
		Label(TEXT("Struggle free!"), Left + 182.f, Y + 34.f, 20.f, Cream);
		Bar(Left + 182.f, Y + 58.f, Width - 210.f, 18.f, Student.GetStatus()->GetStruggle(), Lamp);
		Label(TEXT("Tap A and D in turn"), Left + 182.f, Y + 102.f, 13.f, Muted, 0.f, false);
		return;
	}
	if (State != EIVStudentState::Detained)
	{
		return;
	}
	for (const AIVDetentionChair* Chair : TActorRange<AIVDetentionChair>(GetWorld()))
	{
		if (Chair->GetOccupant() == &Student && Chair->IsTeacherNear())
		{
			const FString Text = TEXT("The teacher is close: detention slows down");
			const float Width = TextWidth(Text, 16.f) + 76.f;
			Panel(Center - Width * 0.5f, 850.f, Width, 52.f, 26.f, Mint);
			Icon(TEXT("IconClock"), Center - Width * 0.5f + 32.f, 876.f, 22.f, Mint);
			Label(Text, Center - Width * 0.5f + 56.f, 876.f, 16.f, Cream);
		}
	}
}

void AIVMatchHUD::DrawCharge(const AIVTeacherCharacter& Teacher)
{
	const float Charge = Teacher.GetCharge();
	if (Charge <= 0.f)
	{
		return;
	}
	const float Center = ViewWidth * 0.5f;
	const bool bFull = Charge >= 1.f;
	const float Radius = bFull ? 34.f + 2.f * FMath::Sin(static_cast<float>(Now) * 14.f) : 32.f;
	Ring(Center, 540.f, Radius, Fade(IVUI::Night, 0.8f));
	Sweep(TEXT("Ring"), Center, 540.f, Radius, Charge, bFull ? Lamp : Cream);
	if (bFull)
	{
		Label(TEXT("Release!"), Center, 596.f, 17.f, Lamp, 0.5f);
	}
}

void AIVMatchHUD::DrawAim(const AIVCharacterBase& Character)
{
	const int32 Slot = Character.GetAimSlot();
	if (Slot == INDEX_NONE)
	{
		return;
	}
	const AIVStudentCharacter* Target = Character.GetAimTarget();
	if (Target)
	{
		Marker(Target->GetActorLocation() + FVector(0.0, 0.0, 130.0), Character.IsA<AIVTeacherCharacter>() ? TEXT("IconNoRunning") : TEXT("IconCover"), FString(), Lamp, false, true);
	}
	struct FHint { const TCHAR* Key; const TCHAR* Text; };
	const FHint Hints[] = { { TEXT("Mouse"), TEXT("Aim") }, { Slot == 0 ? TEXT("Release Q") : TEXT("Release F"), Target ? TEXT("Cast") : TEXT("No target") }, { TEXT("Right click"), TEXT("Cancel") } };
	constexpr float Y = 880.f;
	float Width = 24.f;
	for (const FHint& Hint : Hints)
	{
		Width += KeyWidth(Hint.Key, 13.f) + 10.f + TextWidth(Hint.Text, 14.f, false) + 26.f;
	}
	float X = ViewWidth * 0.5f - Width * 0.5f;
	Panel(X, Y - 28.f, Width, 56.f, 28.f, Target ? Lamp : IVUI::LineColor);
	X += 24.f;
	for (const FHint& Hint : Hints)
	{
		X += Key(Hint.Key, X, Y, 13.f) + 10.f;
		X += Label(Hint.Text, X, Y, 14.f, Cream, 0.f, false) + 26.f;
	}
}

bool AIVMatchHUD::IsInSight(const FVector& Location, const AActor* Ignored) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(IVHudSight), false, PlayerOwner->GetViewTarget());
	Params.AddIgnoredActor(Ignored);
	return !GetWorld()->LineTraceTestByChannel(PlayerOwner->PlayerCameraManager->GetCameraLocation(), Location, ECC_Visibility, Params);
}

void AIVMatchHUD::DrawSlowed(const AIVStudentCharacter* Own)
{
	const TActorIterator<AIVTeacherCharacter> Teacher(GetWorld());
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		if (!Student->HasSpeedReason(EIVSpeedReason::Slowed) || !Student->GetStatus()->IsActive())
		{
			continue;
		}
		const float Left = Student->GetSpeedReasonRatio();
		const float Fly = FMath::Clamp((1.f - Left) * 7.f, 0.f, 1.f);
		const FVector Head = Student->GetActorLocation() + FVector(0.0, 0.0, 135.0);
		const FVector Mouth = Teacher ? Teacher->GetActorLocation() + FVector(0.0, 0.0, 60.0) : Head;
		const auto OnScreen = [this](const FVector& Place, FVector2f& Out)
		{
			const FVector Screen = Project(Place);
			Out = FVector2f(static_cast<float>(Screen.X) / Scale, static_cast<float>(Screen.Y) / Scale);
			return Screen.Z > 0.0;
		};
		FVector2f At;
		const FVector Palm = FMath::Lerp(Mouth, Head, static_cast<double>(Fly));
		if (IsInSight(Palm, Student) && OnScreen(Palm, At))
		{
			const float Size = 22.f + 12.f * FMath::Sin(Fly * UE_PI);
			Disc(At.X, At.Y, Size + 3.f, Cream);
			Disc(At.X, At.Y, Size, Coral);
			Icon(TEXT("IconNoRunning"), At.X, At.Y, Size * 1.2f, FLinearColor::White);
		}
		constexpr float ShoutRatio = 0.6f;
		if (Teacher && Left > ShoutRatio && IsInSight(Mouth, *Teacher) && OnScreen(Mouth + FVector(0.0, 0.0, 100.0), At))
		{
			const float Width = TextWidth(TEXT("No running!"), 20.f) + 40.f;
			Round(At.X - Width * 0.5f, At.Y - 24.f, Width, 48.f, 24.f, Coral);
			Label(TEXT("No running!"), At.X, At.Y, 20.f, FLinearColor::White, 0.5f);
		}
		if (Student == Own)
		{
			const float Center = ViewWidth * 0.5f;
			Picture(TEXT("Vignette"), 0.f, 0.f, ViewWidth, 1080.f, Fade(Coral, 0.55f * FMath::Min(1.f, Left * 5.f)));
			Panel(Center - 170.f, 720.f, 340.f, 72.f, 26.f, Coral);
			Icon(TEXT("IconNoRunning"), Center - 136.f, 756.f, 30.f, Coral);
			Label(TEXT("You are slowed"), Center - 108.f, 743.f, 16.f, Cream);
			Bar(Center - 108.f, 762.f, 252.f, 12.f, Left, Coral);
		}
	}
}

void AIVMatchHUD::DrawPlayers(const AIVGameState& Match, const AIVPlayerState& Own)
{
	// 老师只看得到每个学生的状态，看不到他们在哪里做什么、治疗到几成
	const bool bTeacher = Own.GetTeam() == EIVTeam::Teacher;
	float Y = 74.f;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State || State->GetTeam() != EIVTeam::Student)
		{
			continue;
		}
		const EIVStudentState StudentState = State->GetStudentState();
		const FStateLook Look = GetStateLook(StudentState);
		const bool bUrgent = StudentState == EIVStudentState::Downed || StudentState == EIVStudentState::Carried || StudentState == EIVStudentState::Detained;
		const float Blink = bUrgent ? 0.6f + 0.4f * FMath::Sin(static_cast<float>(Now) * 6.f) : 1.f;
		Panel(56.f, Y - 30.f, 236.f, 60.f, 30.f, bUrgent ? Fade(Coral, Blink) : IVUI::LineColor);
		Portrait(*State, 62.f, Y, 35.f, StudentState == EIVStudentState::Eliminated ? Muted : GetLook(*State).Color, StudentState == EIVStudentState::Eliminated ? 0.25f : 1.f);

		if (const AIVStudentCharacter* Student = State->GetPawn<AIVStudentCharacter>())
		{
			if (StudentState == EIVStudentState::Detained)
			{
				Sweep(TEXT("Ring"), 62.f, Y, 41.f, Student->GetStatus()->GetDetentionProgress(), Coral);
			}
			else if (StudentState == EIVStudentState::Downed && !bTeacher)
			{
				Sweep(TEXT("Ring"), 62.f, Y, 41.f, Student->GetHealTarget()->GetProgress(), Mint);
			}
		}
		// 没事的时候，这一行改成显示正在做什么
		const AIVStudentCharacter* Body = State->GetPawn<AIVStudentCharacter>();
		const FString Activity = Body && !bUrgent && !bTeacher ? DescribeActivity(*Body) : FString();
		const FString Name = State->GetPlayerName();
		const float NameWidth = Label(Name.Len() > 13 ? Name.Left(12) + TEXT("...") : Name, 110.f, Y - 12.f, 14.f, Cream);
		if (State == &Own)
		{
			Label(TEXT("you"), 118.f + NameWidth, Y - 11.f, 10.f, Lamp);
		}
		Icon(Look.Icon, 119.f, Y + 13.f, 15.f, FMath::Lerp(Look.Color, FLinearColor::White, 0.15f));
		Label(Activity.IsEmpty() ? FString(Look.Text) : Activity, 135.f, Y + 13.f, 12.f, FMath::Lerp(Look.Color, FLinearColor::White, 0.35f), 0.f, false);
		Y += 82.f;
	}
}

void AIVMatchHUD::DrawPassword(const AIVPlayerState& Own)
{
	const TArray<int32>& Digits = Own.GetRevealedDigits();
	if (Digits.IsEmpty())
	{
		return;
	}
	constexpr float Cell = 48.f;
	constexpr float Gap = 8.f;
	const float Width = Digits.Num() * (Cell + Gap) - Gap + 36.f;
	const float Left = ViewWidth - 28.f - Width;
	const bool bAll = !Digits.Contains(INDEX_NONE);
	Panel(Left, 60.f, Width, 120.f, 22.f, bAll ? Mint : IVUI::LineColor);
	Icon(bAll ? TEXT("IconUnlock") : TEXT("IconLock"), Left + 28.f, 82.f, 17.f, bAll ? Mint : Lamp);
	Label(bAll ? TEXT("Password complete") : TEXT("Exit password"), Left + 46.f, 82.f, 13.f, Cream);
	for (int32 Index = 0; Index < Digits.Num(); ++Index)
	{
		const bool bKnown = Digits[Index] != INDEX_NONE;
		const float X = Left + 18.f + Index * (Cell + Gap);
		// 刚得到的数字像便签一样弹出来
		const float Age = Index < UE_ARRAY_COUNT(DigitTime) && DigitTime[Index] > 0.0 ? static_cast<float>(Now - DigitTime[Index]) : 10.f;
		const float Pop = bKnown && Age < 0.6f ? 1.f + 0.5f * FMath::Square(1.f - Age / 0.6f) : 1.f;
		const float W = Cell * Pop;
		const float H = 60.f * Pop;
		const float CenterX = X + Cell * 0.5f;
		constexpr float CenterY = 134.f;
		if (bKnown && Age < 2.f)
		{
			Picture(TEXT("Glow"), CenterX - 60.f, CenterY - 60.f, 120.f, 120.f, Fade(Lamp, 1.f - Age * 0.5f));
		}
		Round(CenterX - W * 0.5f, CenterY - H * 0.5f, W, H, 12.f, bKnown ? IVUI::Paper : Track);
		Label(bKnown ? FString::FromInt(Digits[Index]) : FString(TEXT("?")), CenterX, CenterY, (bKnown ? 27.f : 18.f) * Pop, bKnown ? IVUI::Ink : Muted, 0.5f);
	}
}

void AIVMatchHUD::DrawNoise(const AIVStudentCharacter& Student)
{
	ShownNoise = FMath::FInterpTo(ShownNoise, Student.GetNoise()->GetNoiseRatio(), GetWorld()->GetDeltaSeconds(), 10.f);
	const bool bLoud = ShownNoise > 0.75f;
	const FLinearColor Color = bLoud ? Coral : ShownNoise > 0.4f ? Lamp : Mint;
	const float Shake = bLoud ? 2.f * FMath::Sin(static_cast<float>(Now) * 40.f) : 0.f;
	constexpr float Y = 1010.f;
	Panel(28.f, Y - 34.f, 400.f, 68.f, 34.f, bLoud ? Coral : IVUI::LineColor);
	Disc(62.f + Shake, Y, 24.f, Color);
	Icon(bLoud || ShownNoise > 0.4f ? TEXT("IconNoise") : TEXT("IconQuiet"), 62.f + Shake, Y, 24.f, IVUI::Ink);
	// 音量条：越往右越高
	constexpr int32 Bars = 18;
	for (int32 Index = 0; Index < Bars; ++Index)
	{
		const float Threshold = (Index + 0.5f) / Bars;
		const float Height = 10.f + 28.f * Threshold;
		const bool bLit = ShownNoise >= Threshold;
		Round(102.f + Index * 10.f, Y + 19.f - Height, 6.f, Height, 3.f, bLit ? Threshold > 0.75f ? Coral : Threshold > 0.4f ? Lamp : Mint : Track);
	}
	const float CapWidth = Key(TEXT("Ctrl"), 298.f, Y, 12.f, Student.bIsCrouched);
	Label(TEXT("Sneak"), 298.f + CapWidth + 9.f, Y, 13.f, Student.bIsCrouched ? Cream : Muted, 0.f, false);
}

void AIVMatchHUD::DrawAbilities(const AIVCharacterBase& Character)
{
	const IVUI::FRoleLook& Look = IVUI::GetRole(Character.IsA<AIVTeacherCharacter>() ? EIVTeam::Teacher : EIVTeam::Student,
		Character.IsA<AIVStudentCharacter>() ? CastChecked<AIVStudentCharacter>(&Character)->GetRoleData().StudentRole : EIVStudentRole::None);
	constexpr float Radius = 42.f;
	constexpr float Y = 958.f;
	const auto DrawButton = [&](float X, const TCHAR* IconName, const TCHAR* KeyText, const FString& Name, float Remaining, float Cooldown, float Glow, bool bUsable, bool bHeld)
	{
		const bool bReady = Remaining <= 0.f && bUsable;
		if (Glow > 0.f)
		{
			Picture(TEXT("Glow"), X - 90.f, Y - 90.f, 180.f, 180.f, Fade(Look.Color, Glow));
		}
		Picture(TEXT("Shadow"), X - 60.f, Y - 54.f, 120.f, 120.f, Fade(IVUI::Night, 0.55f));
		Disc(X, Y, Radius, IVUI::Glass);
		Disc(X, Y, Radius - 5.f, bReady ? Look.Color : IVUI::Raised);
		Icon(IconName, X, Y, 38.f, bReady ? FLinearColor::White : FLinearColor(0.30f, 0.38f, 0.55f, 1.f));
		if (Remaining > 0.f)
		{
			Sweep(TEXT("Circle"), X, Y, Radius - 5.f, FMath::Clamp(Remaining / FMath::Max(Cooldown, 0.1f), 0.f, 1.f), FLinearColor(0.002f, 0.004f, 0.014f, 0.72f));
			Label(FString::FromInt(FMath::CeilToInt32(Remaining)), X, Y, 25.f, Cream, 0.5f);
		}
		Ring(X, Y, Radius, bHeld ? Lamp : bReady ? Cream : IVUI::LineColor);
		if (bHeld)
		{
			Ring(X, Y, Radius + 6.f + 2.f * FMath::Sin(static_cast<float>(Now) * 8.f), Lamp);
		}
		Key(KeyText, X - KeyWidth(KeyText, 12.f) * 0.5f, Y + 44.f, 12.f);
		Label(Name, X, Y + 74.f, 12.f, bReady ? Cream : Muted, 0.5f, false);
	};

	const TCHAR* Keys[] = { TEXT("Q"), TEXT("F") };
	const TCHAR* Icons[] = { Look.IconQ, Look.IconF };
	const TArray<TSubclassOf<UIVAbility>>& Classes = Character.GetAbilities()->GetAbilityClasses();
	const int32 Count = FMath::Min(Classes.Num(), static_cast<int32>(UE_ARRAY_COUNT(Keys)));
	for (int32 Index = 0; Index < Count; ++Index)
	{
		if (!Classes[Index])
		{
			continue;
		}
		const float Remaining = Character.GetAbilities()->GetCooldownRemaining(Index);
		if (Remaining <= 0.f && SeenCooldown[Index] > 0.f)
		{
			ReadyTime[Index] = Now;
			IVFeedback::Play2D(this, TEXT("Ready"), 0.35f);
		}
		SeenCooldown[Index] = Remaining;
		const UIVAbility* Ability = Classes[Index].GetDefaultObject();
		const float Glow = FMath::Clamp(1.f - static_cast<float>(Now - ReadyTime[Index]) / 1.2f, 0.f, 1.f);
		DrawButton(ViewWidth - 88.f - (Count - 1 - Index) * 124.f, *Icons[Index] ? Icons[Index] : TEXT("IconStar"), Keys[Index], Ability->DisplayName.ToString(), Remaining, Ability->CooldownSeconds, Glow, Character.CanAct(), Character.GetAimSlot() == Index);
	}
	if (const AIVTeacherCharacter* Teacher = Cast<AIVTeacherCharacter>(&Character))
	{
		DrawButton(ViewWidth - 88.f - Count * 124.f, TEXT("IconRuler"), TEXT("Left click"), TEXT("Attack"), 0.f, 1.f, 0.f, Teacher->CanAct() && !Teacher->GetCarriedStudent(), Teacher->GetCharge() > 0.f);
	}
}

void AIVMatchHUD::DrawInteraction(const AIVCharacterBase& Character, const AIVPlayerState& Own)
{
	if (Character.GetAimSlot() != INDEX_NONE)
	{
		const AIVStudentCharacter* Aimed = Character.GetAimTarget();
		HighlightTarget(Aimed ? Aimed->GetHealTarget() : nullptr);
		return;	// 这个位置给瞄准提示用
	}
	const UIVInteractionComponent* Interaction = Character.GetInteraction();
	const UIVInteractableComponent* Active = Interaction->GetActiveTarget();
	const UIVInteractableComponent* Target = Active ? Active : Interaction->FindBestTarget();
	// 已经在做了就不用再提示；抱着学生时椅子本来就在发光
	const bool bGlowing = Target && Target->GetOwner()->IsA<AIVDetentionChair>() && Character.IsA<AIVTeacherCharacter>();
	HighlightTarget(Active || bGlowing ? nullptr : Target);
	if (!Target)
	{
		return;
	}
	const bool bTeacher = Character.IsA<AIVTeacherCharacter>();
	FPrompt Prompt = DescribeTarget(*Target->GetOwner(), bTeacher, GetWorld()->GetGameState<AIVGameState>()->GetLastStudent() == Target->GetOwner());
	// 按一次的动作开始以后，按键就没用了，不再显示按键
	const bool bShowKey = Prompt.bHold || !Active;
	if (Active && Target->GetOwner()->IsA<AIVComputerTerminal>())
	{
		Prompt.Text = TEXT("Hacking...  let go or move to stop");
	}
	const float Center = ViewWidth * 0.5f;
	constexpr float Y = 880.f;
	const float Progress = Target->GetProgress();
	// 倒地学生的恢复进度是学生的事，老师按一下就抱起来
	const bool bBar = Active || (Progress > 0.f && !(bTeacher && Target->GetOwner()->IsA<AIVStudentCharacter>()));
	const FString Percent = FString::Printf(TEXT("%d%%"), FMath::RoundToInt32(Progress * 100.f));
	const float ActionWidth = TextWidth(Prompt.Text, 17.f);
	const float HoldWidth = TextWidth(Prompt.bHold ? TEXT("HOLD") : TEXT("PRESS"), 10.f);
	const float Width = FMath::Max(ActionWidth + (bShowKey ? HoldWidth + 152.f + KeyWidth(Prompt.Key, 16.f) - KeyWidth(TEXT("E"), 16.f) : 90.f), bBar ? 440.f : 0.f);
	const float X = Center - Width * 0.5f;
	const float Height = bBar ? 92.f : 60.f;
	Panel(X, Y - 30.f, Width, Height, 26.f, Active ? Lamp : IVUI::LineColor);
	float TextLeft = X + 62.f;
	if (bShowKey)
	{
		Label(Prompt.bHold ? TEXT("HOLD") : TEXT("PRESS"), X + 22.f, Y, 10.f, Muted);
		TextLeft = X + HoldWidth + Key(Prompt.Key, X + 32.f + HoldWidth, Y, 16.f, Active != nullptr) + 82.f;
	}
	Icon(Prompt.Icon, TextLeft - 24.f, Y, 24.f, Lamp);
	Label(Prompt.Text, TextLeft, Y, 17.f, Cream);
	if (bBar)
	{
		Bar(X + 24.f, Y + 32.f, Width - 104.f, 14.f, Progress, Active ? Lamp : Muted);
		Label(Percent, X + Width - 22.f, Y + 39.f, 13.f, Cream, 1.f);
	}

	// 出口键盘：已经输对几位、现在要输哪一位
	const AIVExitDoor* Door = Cast<AIVExitDoor>(Target->GetOwner());
	const TArray<int32>& Digits = Own.GetRevealedDigits();
	if (!Door || Digits.IsEmpty())
	{
		return;
	}
	constexpr float Cell = 58.f;
	const float Left = Center - Digits.Num() * (Cell + 10.f) * 0.5f + 5.f;
	const float Top = Y - 128.f;
	Panel(Left - 18.f, Top - 16.f, Digits.Num() * (Cell + 10.f) + 26.f, 102.f, 24.f, Mint);
	for (int32 Index = 0; Index < Digits.Num(); ++Index)
	{
		const float CellX = Left + Index * (Cell + 10.f);
		const bool bTyped = Index < Door->GetCorrectDigits();
		const bool bNext = Index == Door->GetCorrectDigits();
		const float Blink = 0.55f + 0.45f * FMath::Sin(static_cast<float>(Now) * 5.f);
		Round(CellX, Top, Cell, 70.f, 14.f, bTyped ? Mint : Track);
		if (bNext)
		{
			NineSlice(TEXT("RoundLine"), CellX - 3.f, Top - 3.f, Cell + 6.f, 76.f, 16.f, Fade(Lamp, Blink));
		}
		const FString Digit = Digits[Index] == INDEX_NONE ? FString(TEXT("?")) : FString::FromInt(Digits[Index]);
		Label(Digit, CellX + Cell * 0.5f, Top + 35.f, 28.f, bTyped ? IVUI::Ink : bNext ? Lamp : Muted, 0.5f);
	}
}

void AIVMatchHUD::DrawCalibration(const AIVStudentCharacter& Student)
{
	const UIVCalibrationComponent* Calibration = Student.GetCalibration();
	const float Center = ViewWidth * 0.5f;
	constexpr float Width = 560.f;
	constexpr float Y = 690.f;
	const float Left = Center - Width * 0.5f;
	if (Calibration->IsActive())
	{
		const float ZoneWidth = Calibration->GetZoneSize() * Width;
		const float ZoneLeft = Left + Calibration->GetZoneStart() * Width;
		const float PerfectWidth = ZoneWidth * UIVCalibrationComponent::PerfectRatio;
		Panel(Left - 28.f, Y - 74.f, Width + 56.f, 124.f, 28.f, BrightSky);
		const float SpaceWidth = TextWidth(TEXT("Space"), 15.f) + 24.f;
		const FString Hint = TEXT("in the coloured zone");
		const float Row = SpaceWidth + 12.f + TextWidth(Hint, 15.f);
		Key(TEXT("Space"), Center - Row * 0.5f, Y - 44.f, 15.f);
		Label(Hint, Center - Row * 0.5f + SpaceWidth + 12.f, Y - 44.f, 15.f, Cream);
		Round(Left, Y - 6.f, Width, 32.f, 16.f, Track);
		Round(ZoneLeft, Y - 6.f, ZoneWidth, 32.f, 10.f, IVUI::Sky);
		Round(ZoneLeft + (ZoneWidth - PerfectWidth) * 0.5f, Y - 6.f, PerfectWidth, 32.f, 6.f, Lamp);
		const float Pointer = Left + Calibration->GetPointer() * Width;
		Picture(TEXT("Glow"), Pointer - 40.f, Y - 30.f, 80.f, 80.f, Fade(FLinearColor::White, 0.7f));
		Round(Pointer - 4.f, Y - 16.f, 8.f, 52.f, 4.f, FLinearColor::White);
		return;
	}
	const double ResultTime = Calibration->GetLastResultTime();
	const EIVCalibrationResult Result = Calibration->GetLastResult();
	const float Age = static_cast<float>(Now - ResultTime);
	constexpr float ShowSeconds = 1.f;
	if (Age >= ShowSeconds || Result == EIVCalibrationResult::None)
	{
		return;
	}
	if (SeenCalibration != ResultTime)
	{
		SeenCalibration = ResultTime;
		IVFeedback::Play2D(this, Result == EIVCalibrationResult::Failed ? TEXT("Miss") : Result == EIVCalibrationResult::Perfect ? TEXT("Perfect") : TEXT("Ready"), 0.8f);
		if (Result == EIVCalibrationResult::Failed)
		{
			Flash(Coral);
		}
	}
	const float Pop = 1.f + 0.6f * FMath::Square(FMath::Max(0.f, 1.f - Age / 0.25f));
	Opacity = FMath::Clamp((ShowSeconds - Age) / 0.35f, 0.f, 1.f);
	const FLinearColor Color = Result == EIVCalibrationResult::Failed ? Coral : Result == EIVCalibrationResult::Perfect ? Lamp : BrightSky;
	const float Rise = Age * 24.f;
	Picture(TEXT("Glow"), Center - 240.f, Y - 100.f - Rise, 480.f, 200.f, Fade(IVUI::Night, 0.9f));
	Label(Result == EIVCalibrationResult::Failed ? TEXT("MISSED") : Result == EIVCalibrationResult::Perfect ? TEXT("PERFECT!") : TEXT("GOOD"), Center, Y - 8.f - Rise, 34.f * Pop, Color, 0.5f);
	if (Result != EIVCalibrationResult::Normal)
	{
		Label(Result == EIVCalibrationResult::Failed ? TEXT("The teacher heard it") : TEXT("Bonus progress"), Center, Y + 32.f - Rise, 14.f, Cream, 0.5f, false);
	}
	Opacity = 1.f;
}

// ---------------------------------------------------------------- 场景标记

void AIVMatchHUD::DrawTeacherMarkers()
{
	const AIVPlayerController* Controller = Cast<AIVPlayerController>(PlayerOwner);
	if (!Controller)
	{
		return;
	}
	// 新的在后面；同一个地方只画最新的一个，文字才不会叠在一起
	const auto& Reveals = Controller->GetRevealMarkers();
	TArray<FVector> Drawn;
	for (int32 Index = Reveals.Num() - 1; Index >= 0; --Index)
	{
		const FIVRevealMarker& Reveal = Reveals[Index];
		constexpr double SamePlace = 400.0;
		if (Reveal.EndTime <= Now || Drawn.ContainsByPredicate([&](const FVector& Other) { return FVector::DistSquared(Other, Reveal.Location) < FMath::Square(SamePlace); }))
		{
			continue;
		}
		Drawn.Add(Reveal.Location);
		if (Reveal.Who.IsValid())
		{
			// 点名找到的人：标记跟着走
			Marker(Reveal.Who->GetActorLocation() + FVector(0.0, 0.0, 150.0), TEXT("IconSprint"), TEXT("Student"), Coral, true, true);
			continue;
		}
		const TCHAR* Reason = TEXT("Noise");
		const TCHAR* IconName = TEXT("IconNoise");
		switch (Reveal.Reason)
		{
		case EIVRevealReason::CalibrationFailed: Reason = TEXT("Computer error"); IconName = TEXT("IconWarning"); break;
		case EIVRevealReason::WrongPassword: Reason = TEXT("Wrong password"); IconName = TEXT("IconLock"); break;
		case EIVRevealReason::RollCall: Reason = TEXT("Student"); IconName = TEXT("IconSprint"); break;
		default: break;
		}
		Marker(Reveal.Location, IconName, Reason, Coral, true, true);
	}
}

void AIVMatchHUD::UpdateComputers(const AActor* Viewer, bool bTeacher)
{
	constexpr double SwitchDistance = 100.0;	// 要近这么多才换一台，站在两台中间时不会来回跳
	const auto IsOpen = [](const AIVComputerTerminal* Terminal) { return Terminal && Terminal->IsEnabledForMatch() && !Terminal->IsCompleted(); };
	if (Viewer && !bTeacher)
	{
		const AIVComputerTerminal* Nearest = NearComputer.Get();
		double Best = IsOpen(Nearest) ? Viewer->GetDistanceTo(Nearest) - SwitchDistance : TNumericLimits<double>::Max();
		Nearest = IsOpen(Nearest) ? Nearest : nullptr;
		for (const AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
		{
			const double Distance = Viewer->GetDistanceTo(Terminal);
			if (IsOpen(Terminal) && Distance < Best)
			{
				Nearest = Terminal;
				Best = Distance;
			}
		}
		NearComputer = Nearest;
	}
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const bool bHacking = Match && Match->GetPhase() != EIVMatchPhase::ExitPowered;
	for (const AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		// M_Outline 用这个数字选颜色：1 蓝 = 还没修好，2 绿 = 修好了
		int32 Color = 0;
		if (Viewer && IsOpen(Terminal) && (bTeacher || Terminal == NearComputer.Get()))
		{
			Color = 1;
		}
		else if (Viewer && bTeacher && bHacking && Terminal->IsCompleted())
		{
			Color = 2;
		}
		TInlineComponentArray<UMeshComponent*> Meshes(Terminal);
		for (UMeshComponent* Mesh : Meshes)
		{
			Mesh->SetCustomDepthStencilValue(Color);
			Mesh->SetRenderCustomDepth(Color > 0);
		}
	}
	// 通电后，两扇大门的密码机：蓝 = 还没开，绿 = 开了
	const bool bPowered = Viewer && Match && Match->GetPhase() == EIVMatchPhase::ExitPowered;
	for (AIVExitDoor* Door : TActorRange<AIVExitDoor>(GetWorld()))
	{
		Door->SetKeypadOutline(!bPowered ? 0 : Door->IsOpen() ? 2 : 1);
	}
}

void AIVMatchHUD::DrawEscapeMarkers(const AIVStudentCharacter& Student)
{
	constexpr double DangerDistance = 1500.0;
	constexpr double UsefulDistance = 1200.0;
	constexpr int32 MaxShown = 3;
	const TActorIterator<AIVTeacherCharacter> Teacher(GetWorld());
	if (!Teacher || !Student.GetStatus()->IsActive() || Student.GetInteraction()->GetActiveTarget() || Student.GetDistanceTo(*Teacher) > DangerDistance)
	{
		return;
	}
	TArray<const AActor*> Spots;
	for (const AIVVaultPoint* Vault : TActorRange<AIVVaultPoint>(GetWorld()))
	{
		if (!Student.IsVaultBlocked(Vault) && Student.GetDistanceTo(Vault) < UsefulDistance)
		{
			Spots.Add(Vault);
		}
	}
	for (const AIVBookCart* Cart : TActorRange<AIVBookCart>(GetWorld()))
	{
		if (Cart->GetCartState() != EIVCartState::Broken && Student.GetDistanceTo(Cart) < UsefulDistance)
		{
			Spots.Add(Cart);
		}
	}
	Spots.Sort([&Student](const AActor& A, const AActor& B) { return Student.GetSquaredDistanceTo(&A) < Student.GetSquaredDistanceTo(&B); });
	for (int32 Index = 0; Index < FMath::Min(Spots.Num(), MaxShown); ++Index)
	{
		const AIVBookCart* Cart = Cast<AIVBookCart>(Spots[Index]);
		Marker(Spots[Index]->GetActorLocation() + FVector(0.0, 0.0, 150.0), Cart && Cart->GetCartState() == EIVCartState::Standing ? TEXT("IconCart") : TEXT("IconJump"), FString(), FMath::Lerp(Lamp, FLinearColor::Black, 0.35f), false);
	}
}

void AIVMatchHUD::DrawSharedMarkers(const AIVGameState& Match, bool bTeacher)
{
	if (bTeacher)
	{
		return;
	}
	for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		const EIVStudentState State = Student->GetStatus()->GetState();
		if (Student == PlayerOwner->GetPawn() || Student == PlayerOwner->GetViewTarget() || IV::IsFinalState(State))
		{
			continue;
		}
		const AIVPlayerState* PlayerInfo = Student->GetPlayerState<AIVPlayerState>();
		const bool bNeedsHelp = !IV::IsActiveState(State);
		Marker(Student->GetActorLocation() + FVector(0.0, 0.0, 120.0), bNeedsHelp ? TEXT("IconHelp") : TEXT("IconUser"), PlayerInfo ? PlayerInfo->GetPlayerName() : FString(),
			bNeedsHelp ? Coral : PlayerInfo ? GetLook(*PlayerInfo).Color : Muted, bNeedsHelp, bNeedsHelp);
	}
}

void AIVMatchHUD::Marker(const FVector& Location, const TCHAR* IconName, const FString& Text, const FLinearColor& Color, bool bClamp, bool bPulse)
{
	const APlayerCameraManager* Camera = PlayerOwner->PlayerCameraManager;
	if (!Camera)
	{
		return;
	}
	constexpr float Margin = 90.f;
	const FVector Local = Camera->GetCameraRotation().UnrotateVector(Location - Camera->GetCameraLocation());	// X 前、Y 右、Z 上
	const FVector Screen = Project(Location);
	float X = Screen.X / Scale;
	float Y = Screen.Y / Scale;
	const bool bVisible = Local.X > 1.0 && Screen.Z > 0.0 && X > 0.f && X < ViewWidth && Y > 0.f && Y < 1080.f;
	if (!bVisible)
	{
		if (!bClamp)
		{
			return;
		}
		// 从画面中心朝目标方向推到边缘
		FVector2D Direction(Local.Y, -Local.Z);
		if (!Direction.Normalize())
		{
			Direction = FVector2D(0.0, 1.0);
		}
		const float HalfWidth = ViewWidth * 0.5f - Margin;
		const float HalfHeight = 540.f - Margin * 2.f;
		const float Reach = FMath::Min(HalfWidth / FMath::Max(FMath::Abs(Direction.X), 0.001), HalfHeight / FMath::Max(FMath::Abs(Direction.Y), 0.001));
		X = ViewWidth * 0.5f + Direction.X * Reach;
		Y = 540.f + Direction.Y * Reach;
		Icon(TEXT("IconArrow"), X + Direction.X * 38.f, Y + Direction.Y * 38.f, 20.f, Color, FMath::RadiansToDegrees(FMath::Atan2(Direction.X, -Direction.Y)));
	}
	if (bPulse)
	{
		const float Wave = static_cast<float>(FMath::Fmod(Now, 1.1) / 1.1);
		Ring(X, Y, 20.f + 44.f * Wave, Fade(Color, 1.f - Wave));
	}
	const double Meters = Local.Size() / 100.0;
	// 越远越小，远处不会糊成一片
	const float Size = bVisible ? FMath::GetMappedRangeValueClamped(FVector2f(8.f, 45.f), FVector2f(1.f, 0.72f), static_cast<float>(Meters)) : 1.f;
	Disc(X, Y, 21.f * Size, Fade(IVUI::Night, 0.75f));
	Disc(X, Y, 18.f * Size, Color);
	Icon(IconName, X, Y, 20.f * Size, FLinearColor::White);
	const FString Caption = (Text.IsEmpty() ? FString() : Text + TEXT("  ")) + FString::Printf(TEXT("%dm"), FMath::RoundToInt32(Meters));
	Label(Caption, X, Y + 33.f * Size, 12.f * FMath::Max(Size, 0.9f), Cream, 0.5f);
}

// ---------------------------------------------------------------- 地图

void AIVMatchHUD::CollectMap()
{
	for (const AActor* Actor : TActorRange<AActor>(GetWorld()))
	{
		const bool bWall = Actor->ActorHasTag(TEXT("MapWall"));
		if (!bWall && !Actor->ActorHasTag(TEXT("MapShelf")))
		{
			continue;
		}
		FVector Center;
		FVector Extent;
		Actor->GetActorBounds(false, Center, Extent);
		const FBox2D Area(FVector2D(Center - Extent), FVector2D(Center + Extent));
		(bWall ? MapWalls : MapShelves).Add(Area);
		MapBounds += Area;
	}
}

void AIVMatchHUD::DrawMap(const AIVGameState& Match, bool bTeacher)
{
	if (!MapBounds.bIsValid)
	{
		return;
	}
	const bool bLarge = PlayerOwner->IsInputKeyDown(EKeys::Tab);
	const FVector2D World = MapBounds.GetSize();
	const float Width = bLarge ? 1080.f : 300.f;
	const float Ratio = Width / static_cast<float>(World.X);
	const float Height = static_cast<float>(World.Y) * Ratio;
	const float Left = bLarge ? (ViewWidth - Width) * 0.5f : ViewWidth - 44.f - Width;
	const float Top = bLarge ? 170.f : bTeacher ? 76.f : 212.f;
	const float Size = bLarge ? 2.f : 1.f;
	Panel(Left - 16.f, Top - 16.f, Width + 32.f, Height + 32.f, 22.f, bLarge ? Lamp : IVUI::LineColor);

	const auto ToMap = [&](const FVector& Location) { return FVector2f(Left + static_cast<float>(Location.X - MapBounds.Min.X) * Ratio, Top + static_cast<float>(Location.Y - MapBounds.Min.Y) * Ratio); };
	const auto DrawAreas = [&](const TArray<FBox2D>& Areas, const FLinearColor& Color, float Thinnest)
	{
		for (const FBox2D& Area : Areas)
		{
			const FVector2f Corner = ToMap(FVector(Area.Min, 0.0));
			const FVector2f Extent(FMath::Max(static_cast<float>(Area.GetSize().X) * Ratio, Thinnest), FMath::Max(static_cast<float>(Area.GetSize().Y) * Ratio, Thinnest));
			Block(Corner.X, Corner.Y, Extent.X, Extent.Y, Color);
		}
	};
	DrawAreas(MapShelves, FLinearColor(0.10f, 0.15f, 0.29f, 1.f), 2.f);
	DrawAreas(MapWalls, FLinearColor(0.42f, 0.52f, 0.76f, 1.f), 2.f);
	for (const AIVVaultPoint* Vault : TActorRange<AIVVaultPoint>(GetWorld()))
	{
		const FVector2f At = ToMap(Vault->GetActorLocation());
		const FVector2f Half = FMath::Abs(Vault->GetActorForwardVector().X) > 0.5 ? FVector2f(1.5f, 6.f) : FVector2f(6.f, 1.5f);
		Block(At.X - Half.X * Size, At.Y - Half.Y * Size, Half.X * 2.f * Size, Half.Y * 2.f * Size, Lamp);
	}

	const auto Pin = [&](const AActor& Actor, const TCHAR* IconName, const FLinearColor& Color, float Radius)
	{
		const FVector2f At = ToMap(Actor.GetActorLocation());
		Disc(At.X, At.Y, Radius * Size, Color);
		Icon(IconName, At.X, At.Y, Radius * 1.3f * Size, IVUI::Ink);
	};
	for (const AIVExitDoor* Door : TActorRange<AIVExitDoor>(GetWorld()))
	{
		// 大门只画成墙上的一段，不用图标
		const FVector2f At = ToMap(Door->GetActorLocation());
		const FVector2f Half = FMath::Abs(Door->GetActorForwardVector().X) > 0.5 ? FVector2f(2.f, 8.f) : FVector2f(8.f, 2.f);
		Block(At.X - Half.X * Size, At.Y - Half.Y * Size, Half.X * 2.f * Size, Half.Y * 2.f * Size, Match.GetPhase() == EIVMatchPhase::ExitPowered ? Mint : Muted);
	}
	if (!bTeacher)
	{
		// 学生看得到队友，看不到老师
		for (const AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
		{
			const EIVStudentState State = Student->GetStatus()->GetState();
			const AIVPlayerState* Info = Student->GetPlayerState<AIVPlayerState>();
			if (Info && Student != PlayerOwner->GetViewTarget() && !IV::IsFinalState(State))
			{
				Pin(*Student, IV::IsActiveState(State) ? TEXT("IconUser") : TEXT("IconHelp"), IV::IsActiveState(State) ? GetLook(*Info).Color : Coral, 8.f);
			}
		}
	}
	if (const AActor* Viewer = PlayerOwner->GetViewTarget())
	{
		const FVector2f At = ToMap(Viewer->GetActorLocation());
		Disc(At.X, At.Y, 10.f * Size, IVUI::Night);
		// 图标朝上是 0 度；世界的 +X 在地图上朝右
		Icon(TEXT("IconArrow"), At.X, At.Y, 16.f * Size, Cream, static_cast<float>(PlayerOwner->GetControlRotation().Yaw) + 90.f);
	}
	if (!bLarge)
	{
		const float CapWidth = Key(TEXT("Tab"), Left, Top + Height + 34.f, 11.f);
		Label(TEXT("Hold for the big map"), Left + CapWidth + 9.f, Top + Height + 34.f, 11.f, Muted, 0.f, false);
	}
}

// ---------------------------------------------------------------- 结算

void AIVMatchHUD::DrawResult(const AIVGameState& Match, const AIVPlayerState& Own)
{
	const float Age = static_cast<float>(Now - PhaseTime);
	const auto Appear = [Age](float Delay) { return FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp((Age - Delay) / 0.4f, 0.f, 1.f), 3.f); };
	Picture(TEXT("Circle"), -ViewWidth, -1080.f, ViewWidth * 3.f, 3240.f, Fade(FLinearColor(0.003f, 0.008f, 0.028f, 1.f), 0.86f * Appear(0.f)));

	const float Center = ViewWidth * 0.5f;
	const EIVMatchResult Result = Match.GetResult();
	const TCHAR* Title = TEXT("Match cancelled");
	const TCHAR* Detail = TEXT("The teacher left the match.");
	switch (Result)
	{
	case EIVMatchResult::TeacherPerfect: Title = TEXT("Total victory for the teacher"); Detail = TEXT("Nobody got out."); break;
	case EIVMatchResult::TeacherWin: Title = TEXT("The teacher wins"); Detail = TEXT("Too few students escaped."); break;
	case EIVMatchResult::StudentWin: Title = TEXT("The students win"); Detail = TEXT("Two students made it out."); break;
	case EIVMatchResult::StudentPerfect: Title = TEXT("Every student escaped"); Detail = TEXT("A perfect night at the library."); break;
	default: break;
	}
	const bool bDecided = Result != EIVMatchResult::None && Result != EIVMatchResult::Aborted;
	const bool bStudentsWon = Result == EIVMatchResult::StudentWin || Result == EIVMatchResult::StudentPerfect;
	const bool bWon = bDecided && bStudentsWon == (Own.GetTeam() == EIVTeam::Student);
	const FLinearColor Accent = !bDecided ? Muted : bWon ? Lamp : BrightSky;

	Opacity = Appear(0.1f);
	const float Drop = (1.f - Appear(0.1f)) * -40.f;
	Picture(TEXT("Glow"), Center - 520.f, 20.f + Drop, 1040.f, 380.f, Fade(Accent, 0.30f));
	Disc(Center, 150.f + Drop, 58.f, Accent);
	Icon(!bDecided ? TEXT("IconLeave") : bWon ? TEXT("IconTrophy") : TEXT("IconMoon"), Center, 150.f + Drop, 62.f, IVUI::Ink);
	Label(!bDecided ? TEXT("NO RESULT") : bWon ? TEXT("YOU WON!") : TEXT("BETTER LUCK NEXT TIME"), Center, 252.f + Drop, 42.f, Accent, 0.5f);
	Label(FString::Printf(TEXT("%s.  %s"), Title, Detail), Center, 312.f + Drop, 17.f, Cream, 0.5f, false);

	// 本局最佳：赢的一方里贡献最多的人
	TArray<const AIVPlayerState*> Rows;
	const AIVPlayerState* Best = nullptr;
	int32 BestScore = -1;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (!State || State->GetTeam() == EIVTeam::None)
		{
			continue;
		}
		Rows.Add(State);
		const FIVPlayerStats& Stats = State->GetStats();
		const bool bTeacher = State->GetTeam() == EIVTeam::Teacher;
		const int32 Score = bTeacher ? 100 : Stats.TerminalsCompleted * 2 + Stats.Rescues * 2 + (State->GetStudentState() == EIVStudentState::Escaped ? 1 : 0);
		if (bDecided && bTeacher != bStudentsWon && Score > BestScore)
		{
			Best = State;
			BestScore = Score;
		}
	}
	Rows.StableSort([](const AIVPlayerState& A, const AIVPlayerState& B) { return A.GetTeam() == EIVTeam::Teacher && B.GetTeam() != EIVTeam::Teacher; });

	constexpr float Width = 1180.f;
	const float Left = Center - Width * 0.5f;
	float Y = 372.f;
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const AIVPlayerState& State = *Rows[Index];
		const IVUI::FRoleLook& Look = GetLook(State);
		const bool bTeacher = State.GetTeam() == EIVTeam::Teacher;
		const FIVPlayerStats& Stats = State.GetStats();
		const float In = Appear(0.35f + Index * 0.12f);
		Opacity = In;
		const float X = Left + (1.f - In) * 70.f;
		Panel(X, Y, Width, 112.f, 28.f, &State == &Own ? Lamp : IVUI::LineColor);
		Portrait(State, X + 66.f, Y + 56.f, 46.f, Look.Color);
		const float NameWidth = Label(State.GetPlayerName(), X + 132.f, Y + 40.f, 21.f, Cream);
		if (&State == Best)
		{
			const float BadgeLeft = X + 132.f + NameWidth + 18.f;
			const float BadgeWidth = TextWidth(TEXT("Star of the night"), 12.f) + 46.f;
			Round(BadgeLeft, Y + 24.f, BadgeWidth, 32.f, 16.f, Lamp);
			Icon(TEXT("IconMedal"), BadgeLeft + 20.f, Y + 40.f, 18.f, IVUI::Ink);
			Label(TEXT("Star of the night"), BadgeLeft + 34.f, Y + 40.f, 12.f, IVUI::Ink);
		}
		Label(Look.Name, X + 132.f, Y + 76.f, 14.f, FMath::Lerp(Look.Color, FLinearColor::White, 0.45f), 0.f, false);

		const auto Stat = [&](float StatX, const TCHAR* IconName, const TCHAR* Name, int32 Value)
		{
			Icon(IconName, StatX - 28.f, Y + 44.f, 26.f, Value > 0 ? Lamp : Muted);
			Label(FString::FromInt(Value), StatX, Y + 44.f, 24.f, Value > 0 ? Cream : Muted);
			Label(Name, StatX - 8.f, Y + 82.f, 12.f, Muted, 0.5f, false);
		};
		if (bTeacher)
		{
			Stat(X + 720.f, TEXT("IconRuler"), TEXT("Hits"), Stats.Hits);
			Stat(X + 880.f, TEXT("IconChair"), TEXT("Detentions"), Stats.Detentions);
		}
		else
		{
			Stat(X + 720.f, TEXT("IconComputer"), TEXT("Computers"), Stats.TerminalsCompleted);
			Stat(X + 880.f, TEXT("IconHelp"), TEXT("Rescues"), Stats.Rescues);
			const FStateLook StateLook = GetStateLook(State.GetStudentState());
			const float ChipWidth = TextWidth(StateLook.Text, 14.f) + 58.f;
			Round(X + Width - 28.f - ChipWidth, Y + 36.f, ChipWidth, 40.f, 20.f, StateLook.Color);
			Icon(StateLook.Icon, X + Width - 28.f - ChipWidth + 25.f, Y + 56.f, 19.f, IVUI::Ink);
			Label(StateLook.Text, X + Width - 28.f - ChipWidth + 42.f, Y + 56.f, 14.f, IVUI::Ink);
		}
		Y += 126.f;
	}
	Opacity = Appear(1.f);
	const int32 SecondsLeft = FMath::Max(0, FMath::CeilToInt32(UIVMatchConfig::Get(this).ResultSeconds - Age));
	Label(FString::Printf(TEXT("Back to the lobby in %d"), SecondsLeft), Center, 1000.f, 15.f, Muted, 0.5f, false);
	Opacity = 1.f;
}

// ---------------------------------------------------------------- 绘制工具

float AIVMatchHUD::TextWidth(const FString& Text, float Size, bool bBold) const
{
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	return Measure->Measure(Text, IVUI::TextFont(FMath::Max(6.f, Size * Scale), bBold)).X / Scale;
}

float AIVMatchHUD::Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align, bool bBold)
{
	const FSlateFontInfo Font = IVUI::TextFont(FMath::Max(6.f, Size * Scale), bBold);
	const FVector2D Extent = FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font));
	FCanvasTextItem Item(FVector2D(FMath::RoundToDouble(X * Scale - Extent.X * Align), FMath::RoundToDouble(Y * Scale - Extent.Y * 0.5)), FText::FromString(Text), Font, Fade(Color, Opacity));
	if (Color.GetLuminance() > 0.1f)
	{
		Item.EnableShadow(FLinearColor(0.f, 0.f, 0.02f, 0.55f * Opacity), FVector2D(0.0, FMath::Max(1.f, 1.5f * Scale)));
	}
	Canvas->DrawItem(Item);
	return Extent.X / Scale;
}

void AIVMatchHUD::Picture(const TCHAR* Name, float X, float Y, float Width, float Height, const FLinearColor& Color, const FVector2D& UV0, const FVector2D& UV1)
{
	const UTexture2D* Texture = IVUI::Picture(Name);
	if (!Texture || !Texture->GetResource())
	{
		return;
	}
	FCanvasTileItem Item(FVector2D(X * Scale, Y * Scale), Texture->GetResource(), FVector2D(Width * Scale, Height * Scale), UV0, UV1, Fade(Color, Opacity));
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::Icon(const TCHAR* Name, float CenterX, float CenterY, float Size, const FLinearColor& Color, float Degrees)
{
	const UTexture2D* Texture = IVUI::Picture(Name);
	if (!Texture || !Texture->GetResource())
	{
		return;
	}
	FCanvasTileItem Item(FVector2D((CenterX - Size * 0.5f) * Scale, (CenterY - Size * 0.5f) * Scale), Texture->GetResource(), FVector2D(Size * Scale), Fade(Color, Opacity));
	Item.BlendMode = SE_BLEND_Translucent;
	Item.Rotation = FRotator(0.0, Degrees, 0.0);
	Item.PivotPoint = FVector2D(0.5, 0.5);
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::NineSlice(const TCHAR* Name, float X, float Y, float Width, float Height, float Corner, const FLinearColor& Color)
{
	constexpr double Cut = 0.375;	// 贴图里圆角占 48 / 128
	Corner = FMath::Min3(Corner, Width * 0.5f, Height * 0.5f);
	// 先对齐到像素，拼接处才不会有缝
	const auto Snap = [this](float Value) { return FMath::RoundToFloat(Value * Scale) / Scale; };
	const float Xs[] = { Snap(X), Snap(X + Corner), Snap(X + Width - Corner), Snap(X + Width) };
	const float Ys[] = { Snap(Y), Snap(Y + Corner), Snap(Y + Height - Corner), Snap(Y + Height) };
	const double Us[] = { 0.0, Cut, 1.0 - Cut, 1.0 };
	for (int32 Row = 0; Row < 3; ++Row)
	{
		for (int32 Column = 0; Column < 3; ++Column)
		{
			const float W = Xs[Column + 1] - Xs[Column];
			const float H = Ys[Row + 1] - Ys[Row];
			if (W > 0.f && H > 0.f)
			{
				Picture(Name, Xs[Column], Ys[Row], W, H, Color, FVector2D(Us[Column], Us[Row]), FVector2D(Us[Column + 1], Us[Row + 1]));
			}
		}
	}
}

void AIVMatchHUD::Round(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Color)
{
	NineSlice(TEXT("Round"), X, Y, Width, Height, Radius, Color);
}

void AIVMatchHUD::Block(float X, float Y, float Width, float Height, const FLinearColor& Color)
{
	FCanvasTileItem Item(FVector2D(X * Scale, Y * Scale), FVector2D(Width * Scale, Height * Scale), Fade(Color, Opacity));
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::Panel(float X, float Y, float Width, float Height, float Radius, const FLinearColor& Outline)
{
	constexpr float Soft = 16.f;
	constexpr float Edge = 2.5f;
	NineSlice(TEXT("Shadow"), X - Soft, Y - Soft + 5.f, Width + Soft * 2.f, Height + Soft * 2.f, Soft + Radius, Fade(IVUI::Night, 0.55f));
	Round(X, Y, Width, Height, Radius, Outline);
	Round(X + Edge, Y + Edge, Width - Edge * 2.f, Height - Edge * 2.f, Radius - Edge, FLinearColor(IVUI::Glass.R, IVUI::Glass.G, IVUI::Glass.B, 0.94f));
}

void AIVMatchHUD::Disc(float CenterX, float CenterY, float Radius, const FLinearColor& Color)
{
	Picture(TEXT("Circle"), CenterX - Radius, CenterY - Radius, Radius * 2.f, Radius * 2.f, Color);
}

void AIVMatchHUD::Ring(float CenterX, float CenterY, float Radius, const FLinearColor& Color)
{
	Picture(TEXT("Ring"), CenterX - Radius, CenterY - Radius, Radius * 2.f, Radius * 2.f, Color);
}

void AIVMatchHUD::Sweep(const TCHAR* Name, float CenterX, float CenterY, float Radius, float Ratio, const FLinearColor& Color)
{
	const UTexture2D* Texture = IVUI::Picture(Name);
	if (Ratio <= 0.f || !Texture || !Texture->GetResource())
	{
		return;
	}
	// 用扇形三角形去裁一张圆形贴图，边缘仍然是贴图的平滑边
	constexpr int32 FullSteps = 48;
	const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FullSteps * FMath::Min(Ratio, 1.f)));
	const FVector2D Center(CenterX * Scale, CenterY * Scale);
	const double Reach = Radius * Scale;
	const FLinearColor Shade = Fade(Color, Opacity);
	const auto Direction = [Ratio, Steps](int32 Step)
	{
		const double Angle = UE_DOUBLE_TWO_PI * FMath::Min(Ratio, 1.f) * Step / Steps;
		return FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle));
	};
	TArray<FCanvasUVTri> Triangles;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const FVector2D A = Direction(Step);
		const FVector2D B = Direction(Step + 1);
		FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
		Triangle.V0_Pos = Center;
		Triangle.V1_Pos = Center + A * Reach;
		Triangle.V2_Pos = Center + B * Reach;
		Triangle.V0_UV = FVector2D(0.5, 0.5);
		Triangle.V1_UV = FVector2D(0.5, 0.5) + A * 0.5;
		Triangle.V2_UV = FVector2D(0.5, 0.5) + B * 0.5;
		Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = Shade;
	}
	FCanvasTriangleItem Item(Triangles, Texture->GetResource());
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void AIVMatchHUD::Bar(float X, float Y, float Width, float Height, float Ratio, const FLinearColor& Color)
{
	Round(X, Y, Width, Height, Height * 0.5f, Track);
	const float Fill = Width * FMath::Clamp(Ratio, 0.f, 1.f);
	if (Fill > 1.f)
	{
		Round(X, Y, FMath::Max(Fill, Height), Height, Height * 0.5f, Color);
	}
}

float AIVMatchHUD::KeyWidth(const FString& Text, float Size) const
{
	return IVUI::GetKeyIcon(Text) ? Size * 2.6f : FMath::Max(TextWidth(Text, Size) + Size * 1.5f, Size * 1.9f);
}

float AIVMatchHUD::Key(const FString& Text, float X, float CenterY, float Size, bool bDown)
{
	const TCHAR* MouseIcon = IVUI::GetKeyIcon(Text);
	const float Height = Size * (MouseIcon ? 2.6f : 1.9f);
	const float Width = KeyWidth(Text, Size);
	const float Press = bDown ? 2.f : 0.f;
	Round(X, CenterY - Height * 0.5f + 3.f, Width, Height, Size * 0.55f, FLinearColor(0.36f, 0.26f, 0.13f, 1.f));
	Round(X, CenterY - Height * 0.5f + Press - 1.f, Width, Height, Size * 0.55f, bDown ? Lamp : IVUI::Paper);
	if (MouseIcon)
	{
		Icon(MouseIcon, X + Width * 0.5f, CenterY + Press - 1.f, Height * 0.86f, IVUI::Ink);
	}
	else
	{
		Label(Text, X + Width * 0.5f, CenterY + Press - 1.f, Size, IVUI::Ink, 0.5f);
	}
	return Width;
}

void AIVMatchHUD::Portrait(const AIVPlayerState& State, float CenterX, float CenterY, float Radius, const FLinearColor& Edge, float Brightness)
{
	Disc(CenterX, CenterY, Radius, Edge);
	Disc(CenterX, CenterY, Radius * 0.90f, FMath::Lerp(IVUI::Night, Edge, 0.30f));
	// 头发可以伸出圆圈上方，像贴纸
	const float Size = Radius * 2.f / 0.98f;
	Picture(GetLook(State).Face, CenterX - Size * 0.5f, CenterY - Size * 0.5f, Size, Size, FLinearColor(Brightness, Brightness, Brightness, 1.f));
}
