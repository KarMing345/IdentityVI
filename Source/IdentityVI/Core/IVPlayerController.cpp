#include "Core/IVPlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Characters/IVEffectsComponent.h"
#include "Characters/IVStudentCharacter.h"
#include "Components/IVCalibrationComponent.h"
#include "Components/IVInteractionComponent.h"
#include "Components/IVStudentStatusComponent.h"
#include "Components/InputComponent.h"
#include "Core/IVCameraManager.h"
#include "Core/IVGameState.h"
#include "Core/IVLobbyGameMode.h"
#include "Core/IVPlayerState.h"
#include "Data/IVMatchConfig.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Online/IVSessionSubsystem.h"
#include "UI/IVHUDWidget.h"
#include "UI/IVLeaveWidget.h"

AIVPlayerController::AIVPlayerController()
{
	PlayerCameraManagerClass = AIVCameraManager::StaticClass();
}

void AIVPlayerController::PawnLeavingGame()
{
	// 在椅子上被淘汰的人离开游戏后，身体仍然留在那里
	if (const AIVStudentCharacter* Student = GetPawn<AIVStudentCharacter>(); Student && Student->GetCollapseTime() >= 0.f)
	{
		UnPossess();
		return;
	}
	Super::PawnLeavingGame();
}

void AIVPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		// 用玩家在主菜单填的名字覆盖引擎生成的"电脑名-一长串编号"
		if (const UIVSessionSubsystem* Sessions = GetGameInstance()->GetSubsystem<UIVSessionSubsystem>())
		{
			SetName(Sessions->GetPlayerName());
		}
	}
	if (IsLocalController() && HUDWidgetClass)
	{
		HUDWidget = CreateWidget<UIVHUDWidget>(this, HUDWidgetClass);
		HUDWidget->AddToViewport();
	}
}

void AIVPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AIVPlayerController::ToggleLeaveMenu);
	InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AIVPlayerController::ToggleLeaveMenu);
	for (const FKey& Key : { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine })
	{
		InputComponent->BindKey(Key, IE_Pressed, this, &AIVPlayerController::SubmitDigit);
	}
}

void AIVPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (AIVStudentCharacter* Student = GetPawn<AIVStudentCharacter>(); Student && IsLocalController())
	{
		// 自动测试没有真的键盘，由测试自己决定按不按
		static const bool bTesting = FParse::Param(FCommandLine::Get(), TEXT("IVSmoke"));
		if (!bTesting)
		{
			Student->GetInteraction()->UpdateHoldKey(IsInputKeyDown(EKeys::LeftMouseButton));
		}
		if (WasInputKeyJustPressed(EKeys::SpaceBar))
		{
			// 左键按着破解时，空格是校准；其他时候是翻越和推架子
			if (Student->GetCalibration()->IsActive())
			{
				Student->GetCalibration()->Submit();
			}
			else if (!Student->GetInteraction()->GetActiveTarget())
			{
				Student->PressInteract(EIVInteractKey::Jump);
			}
		}
		if (Student->GetStatus()->GetState() == EIVStudentState::Carried)
		{
			for (const FKey& Key : { EKeys::A, EKeys::D })
			{
				if (WasInputKeyJustPressed(Key))
				{
					Student->GetStatus()->ServerStruggle(Key == EKeys::D);
				}
			}
		}
	}
	if (AIVCharacterBase* Body = GetPawn<AIVCharacterBase>(); Body && WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		Body->CancelAim();
	}
	UpdateSpectating(WasInputKeyJustPressed(EKeys::LeftMouseButton));
}

void AIVPlayerController::UpdateSpectating(bool bNext)
{
	const AIVGameState* Match = GetWorld()->GetGameState<AIVGameState>();
	const AIVPlayerState* Own = GetPlayerState<AIVPlayerState>();
	if (!Match || !Match->IsPlayPhase() || !Own || Own->GetTeam() != EIVTeam::Student || !IV::IsFinalState(Own->GetStudentState()))
	{
		return;
	}
	if (const AIVStudentCharacter* Body = GetPawn<AIVStudentCharacter>(); Body && Body->GetCollapseTime() >= 0.f && Body->GetCollapseTime() < UIVMatchConfig::Get(this).ChairCollapseSeconds)
	{
		return;	// 先看完自己晕倒
	}
	TArray<AIVStudentCharacter*> Teammates;
	for (AIVStudentCharacter* Student : TActorRange<AIVStudentCharacter>(GetWorld()))
	{
		if (Student != GetPawn() && !IV::IsFinalState(Student->GetStatus()->GetState()))
		{
			Teammates.Add(Student);
		}
	}
	const int32 Current = Teammates.IndexOfByKey(GetViewTarget());
	if (!Teammates.IsEmpty() && (Current == INDEX_NONE || bNext))
	{
		SetViewTarget(Teammates[(Current + 1) % Teammates.Num()]);
	}
}

void AIVPlayerController::SubmitDigit(FKey Key)
{
	static const TArray<FKey> Digits = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	const int32 Digit = Digits.IndexOfByKey(Key);
	if (const AIVCharacterBase* OwnPawn = GetPawn<AIVCharacterBase>(); OwnPawn && Digit != INDEX_NONE)
	{
		OwnPawn->GetInteraction()->ServerSubmitDigit(static_cast<uint8>(Digit));
	}
}

void AIVPlayerController::ServerChooseTeam_Implementation(EIVTeam Team, EIVStudentRole StudentRole)
{
	if (AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>())
	{
		Lobby->HandleChooseTeam(this, Team, StudentRole);
	}
}

void AIVPlayerController::ServerSetReady_Implementation(bool bReady)
{
	AIVPlayerState* State = GetPlayerState<AIVPlayerState>();
	if (State && GetWorld()->GetAuthGameMode<AIVLobbyGameMode>())
	{
		State->SetReady(bReady && State->GetTeam() != EIVTeam::None);
	}
}

void AIVPlayerController::ServerStartMatch_Implementation()
{
	// Listen Server 上，房主就是服务器本机的 Controller
	AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>();
	if (Lobby && IsLocalController())
	{
		Lobby->TryStartMatch();
	}
}

void AIVPlayerController::ServerSetRequiredPlayers_Implementation(int32 Count)
{
	AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>();
	if (Lobby && IsLocalController())
	{
		Lobby->HandleSetRequiredPlayers(Count);
	}
}

void AIVPlayerController::ServerSetMap_Implementation(int32 Index)
{
	AIVLobbyGameMode* Lobby = GetWorld()->GetAuthGameMode<AIVLobbyGameMode>();
	if (Lobby && IsLocalController())
	{
		Lobby->HandleSetMap(Index);
	}
}

void AIVPlayerController::ToggleLeaveMenu()
{
	if (LeaveWidget && LeaveWidget->IsInViewport())
	{
		LeaveWidget->Close();
		return;
	}
	if (GetWorld()->GetGameState<AIVGameState>())	// 只在对局里；大厅界面自己有离开按钮
	{
		LeaveWidget = CreateWidget<UIVLeaveWidget>(this, UIVLeaveWidget::StaticClass());
		LeaveWidget->Open();
	}
}

void AIVPlayerController::ClientRevealLocation_Implementation(FVector Location, float Seconds, EIVRevealReason Reason, AIVStudentCharacter* Who)
{
	const double Now = GetWorld()->GetTimeSeconds();
	RevealMarkers.RemoveAll([Now](const FIVRevealMarker& Marker) { return Marker.EndTime < Now; });
	RevealMarkers.Add({ Location, Now + Seconds, Reason, Who });
	if (const AIVCharacterBase* Body = GetPawn<AIVCharacterBase>(); Body && Who)
	{
		Body->GetEffects()->Outline(*Who, Seconds);
	}
	OnLocationRevealed(Location, Seconds, Reason);
}
