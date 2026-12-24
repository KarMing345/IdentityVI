#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameModeBase.h"
#include "IVLobbyGameMode.generated.h"

class AIVLobbyGameState;
class AIVPlayerController;

UCLASS()
class IDENTITYVI_API AIVLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIVLobbyGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

	/** 位置已被占用时忽略请求；选择改变后自动取消准备。 */
	void HandleChooseTeam(AIVPlayerController* Player, EIVTeam Team, EIVStudentRole StudentRole);
	void HandleSetRequiredPlayers(int32 Count);

	/** 条件见 AIVLobbyGameState::GetStartBlocker。 */
	bool TryStartMatch();

protected:
	UPROPERTY(EditDefaultsOnly, Category = "IV") FString MatchMapPath = TEXT("/Game/IVI/Maps/L_Library");

private:
	AIVLobbyGameState* GetLobbyState() const;

	int32 InitialRequiredPlayers = 0;
	bool bStarting = false;
};
