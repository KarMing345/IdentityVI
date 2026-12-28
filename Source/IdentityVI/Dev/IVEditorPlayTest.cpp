#include "Dev/IVEditorPlay.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Core/IVGameState.h"
#include "Core/IVLobbyGameState.h"
#include "Core/IVPlayerController.h"
#include "Editor.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"
#include "UI/IVUIKit.h"
#include "UObject/UObjectIterator.h"
#include "Settings/LevelEditorPlaySettings.h"
#include "UI/IVUIHUD.h"

namespace
{
	bool ClickPIEButton(UWorld* World, const FString& Label)
	{
		for (TObjectIterator<UIVButton> It; It; ++It)
		{
			if (It->GetWorld() == World && It->GetCachedWidget().IsValid() && It->GetIsEnabled()
				&& It->Label && It->Label->GetText().ToString() == Label)
			{
				It->OnClicked.Broadcast();
				return true;
			}
		}
		return false;
	}

	class FIVCheckPIE : public IAutomationLatentCommand
	{
		double Deadline = FPlatformTime::Seconds() + 100;
		enum { Menu, Lobby, Ready, Match } Step = Menu;
		int32 Expected;
	public:
		explicit FIVCheckPIE(bool bDirect) : Step(bDirect ? Match : Menu), Expected(bDirect ? 2 : 3) {}
		bool Update() override
		{
			if (FPlatformTime::Seconds() > Deadline)
			{
				UE_LOG(LogIV, Error, TEXT("PIE timed out at stage %d"), int32(Step));
				GEditor->RequestEndPlayMap();
				return true;
			}
			UWorld* Host = nullptr;
			TArray<AIVPlayerController*> Players;
			int32 Playing = 0;
			for (const FWorldContext& Context : GEditor->GetWorldContexts())
			{
				UWorld* World = Context.World();
				if (Context.WorldType != EWorldType::PIE || !World || !World->HasBegunPlay()) continue;
				if (World->GetNetMode() == NM_ListenServer) Host = World;
				auto* PC = Cast<AIVPlayerController>(World->GetFirstPlayerController());
				if (!PC || !PC->IsLocalController()) continue;
				if (auto* State = World->GetGameState<AIVLobbyGameState>())
				{
					if (State->PlayerArray.Num() == 3 && State->GetRequiredPlayers() == 3 && PC->GetPlayerState<APlayerState>())
						Players.Add(PC);
				}
				if (auto* State = World->GetGameState<AIVGameState>())
				{
					if (State->GetPhase() == EIVMatchPhase::Decoding && State->PlayerArray.Num() == Expected && PC->GetPawn())
						++Playing;
				}
			}
			if (!Host) return false;
			if (Step == Menu && Host->GetAuthGameMode<AIVMainMenuGameMode>() && Host->GetNumPlayerControllers() == 3)
			{
				if (!ClickPIEButton(Host, TEXT("Host a room"))) return false;
				UE_LOG(LogIV, Display, TEXT("PIE test: host room"));
				Step = Lobby;
			}
			else if (Step == Lobby && Players.Num() == 3)
			{
				UE_LOG(LogIV, Display, TEXT("PIE test: choose roles and ready"));
				for (int32 Index = 0; Index < Players.Num(); ++Index)
				{
					Players[Index]->ServerChooseTeam(Index ? EIVTeam::Student : EIVTeam::Teacher, EIVStudentRole(Index));
					Players[Index]->ServerSetReady(true);
				}
				Step = Ready;
			}
			else if (Step == Ready && Players.Num() == 3 && Host->GetGameState<AIVLobbyGameState>()->GetStartBlocker().IsEmpty())
			{
				if (!ClickPIEButton(Host, TEXT("Start match"))) return false;
				UE_LOG(LogIV, Display, TEXT("PIE test: start match"));
				Step = Match;
			}
			else if (Step == Match && Playing == Expected)
			{
				UE_LOG(LogIV, Display, TEXT("PIE test: all %d players decoding"), Playing);
				GEditor->RequestEndPlayMap();
				return true;
			}
			return false;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FIVEditorPlayTest, "IdentityVI.Editor.Multiplayer",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FIVEditorPlayTest::RunTest(const FString& Parameters)
{
	const FString Map = GEditor->GetEditorWorldContext().World()->GetName();
	const bool bDirect = Map.StartsWith(TEXT("L_Library"));
	if (GEditor->IsPlaySessionInProgress() || (!bDirect && Map != TEXT("L_MainMenu")))
	{
		AddError(TEXT("Open L_MainMenu or one of the L_Library maps and stop PIE before running this test."));
		return false;
	}
	FRequestPlaySessionParams Request;
	Request.EditorPlaySettings = NewObject<ULevelEditorPlaySettings>();
	Request.EditorPlaySettings->SetPlayNetMode(PIE_ListenServer);
	Request.EditorPlaySettings->SetPlayNumberOfClients(bDirect ? 2 : 3);
	Request.EditorPlaySettings->SetRunUnderOneProcess(true);
	GEditor->RequestPlaySession(Request);
	ADD_LATENT_AUTOMATION_COMMAND(FIVCheckPIE(bDirect));
	return true;
}
#endif
