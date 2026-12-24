#include "UI/IVDebugHUD.h"

#include "Characters/IVStudentCharacter.h"
#include "Characters/IVTeacherCharacter.h"
#include "Components/IVInteractableComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVNoiseComponent.h"
#include "Core/IVGameState.h"
#include "Core/IVPlayerController.h"
#include "Core/IVPlayerState.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Interactables/IVComputerTerminal.h"
#include "Interactables/IVExitDoor.h"

namespace
{
	// 引擎内置字体不含中文，临时 HUD 用英文
	template <typename EnumType>
	FString EnumText(EnumType Value)
	{
		return StaticEnum<EnumType>()->GetNameStringByValue(static_cast<int64>(Value));
	}
}

void AIVDebugHUD::DrawHUD()
{
	Super::DrawHUD();
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const AIVPlayerState* Own = PlayerOwner ? PlayerOwner->GetPlayerState<AIVPlayerState>() : nullptr;
	if (!Match || !Own)
	{
		return;
	}

	LineY = 30.f;
	const int32 Seconds = FMath::CeilToInt32(Match->GetRemainingSeconds());
	DrawLine(FString::Printf(TEXT("%s   %02d:%02d   Computers %d/5   Escaped %d"), *EnumText(Match->GetPhase()),
		Seconds / 60, Seconds % 60, Match->GetTerminalsCompleted(), Match->GetEscapedCount()));
	if (Match->GetResult() != EIVMatchResult::None)
	{
		DrawLine(TEXT("RESULT: ") + EnumText(Match->GetResult()) + TEXT("   Returning to lobby..."), FLinearColor::Yellow);
	}

	if (Match->GetPhase() == EIVMatchPhase::WaitingForPlayers)
	{
		DrawLine(TEXT("Waiting for everyone to load..."));
		return;
	}

	const bool bTeacher = Own->GetTeam() == EIVTeam::Teacher;
	DrawLine(TEXT("[Esc] / [F10] leave match"), FLinearColor::Gray);
	DrawLine(bTeacher ? TEXT("You are the TEACHER   [LMB] attack  [E] pick up / chair / break cart")
		: TEXT("You are a STUDENT   [E] hold to interact  [Ctrl] crouch"), bTeacher ? FLinearColor::Red : FLinearColor::Green);

	if (!bTeacher)
	{
		const FString Password = FString::JoinBy(Own->GetRevealedDigits(), TEXT(" "), [](int32 Digit)
		{
			return Digit == INDEX_NONE ? FString(TEXT("_")) : FString::FromInt(Digit);
		});
		DrawLine(TEXT("Password: ") + Password, FLinearColor(0.3f, 0.8f, 1.f));
		if (const AIVStudentCharacter* Student = PlayerOwner->GetPawn<AIVStudentCharacter>())
		{
			DrawLine(FString::Printf(TEXT("Noise: %d%%"), FMath::RoundToInt(Student->GetNoise()->GetNoiseRatio() * 100.f)));
		}
	}

	for (const APlayerState* Player : Match->PlayerArray)
	{
		const AIVPlayerState* State = Cast<AIVPlayerState>(Player);
		if (State && State->GetTeam() == EIVTeam::Student)
		{
			DrawLine(FString::Printf(TEXT("%s%s: %s"), *State->GetPlayerName(), State == Own ? TEXT(" (you)") : TEXT(""), *EnumText(State->GetStudentState())));
		}
	}

	if (bTeacher)
	{
		DrawTeacherMarkers();
	}
	DrawInteraction();
}

void AIVDebugHUD::DrawTeacherMarkers()
{
	for (const AIVComputerTerminal* Terminal : TActorRange<AIVComputerTerminal>(GetWorld()))
	{
		if (Terminal->IsEnabledForMatch() && !Terminal->IsCompleted())
		{
			DrawMarker(Terminal->GetActorLocation() + FVector(0.0, 0.0, 150.0), TEXT("[PC]"), FLinearColor(0.3f, 0.8f, 1.f));
		}
	}
	if (const AIVPlayerController* Controller = Cast<AIVPlayerController>(PlayerOwner))
	{
		for (const FIVRevealMarker& Marker : Controller->GetRevealMarkers())
		{
			if (Marker.EndTime > GetWorld()->GetTimeSeconds())
			{
				DrawMarker(Marker.Location, TEXT("! ") + EnumText(Marker.Reason), FLinearColor::Red);
			}
		}
	}
}

void AIVDebugHUD::DrawInteraction()
{
	const AIVCharacterBase* Character = PlayerOwner->GetPawn<AIVCharacterBase>();
	if (!Character)
	{
		return;
	}
	const UIVInteractionComponent* Interaction = Character->GetInteraction();
	const UIVInteractableComponent* Active = Interaction->GetActiveTarget();
	const UIVInteractableComponent* Target = Active ? Active : Interaction->FindBestTarget();
	if (!Target)
	{
		return;
	}

	FString Text = FString::Printf(TEXT("[E] %s"), *Target->GetOwner()->GetClass()->GetName());
	if (const AIVExitDoor* Door = Cast<AIVExitDoor>(Target->GetOwner()))
	{
		Text = FString::Printf(TEXT("Hold [E] and type digit %d with keys 0-9"), Door->GetCorrectDigits() + 1);
	}
	if (Active)
	{
		Text += FString::Printf(TEXT("   %d%%"), FMath::RoundToInt(Active->GetProgress() * 100.f));
	}
	DrawText(Text, FLinearColor::Yellow, Canvas->SizeX * 0.4f, Canvas->SizeY * 0.75f, GEngine->GetMediumFont(), 1.3f);
}

void AIVDebugHUD::DrawLine(const FString& Text, const FLinearColor& Color)
{
	DrawText(Text, Color, 30.f, LineY, GEngine->GetMediumFont(), 1.2f);
	LineY += 26.f;
}

void AIVDebugHUD::DrawMarker(const FVector& Location, const FString& Label, const FLinearColor& Color)
{
	const FVector Screen = Project(Location);
	if (Screen.Z > 0.0)
	{
		DrawText(Label, Color, Screen.X, Screen.Y, GEngine->GetMediumFont());
	}
}
