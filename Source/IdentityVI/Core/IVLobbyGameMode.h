#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameModeBase.h"
#include "IVLobbyGameMode.generated.h"

class AIVPlayerController;

UCLASS()
class IDENTITYVI_API AIVLobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AIVLobbyGameMode();

	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;

	/** 位置已被占用时忽略请求；选择改变后自动取消准备。 */
	void HandleChooseTeam(AIVPlayerController* Player, EIVTeam Team, EIVStudentRole StudentRole);

	/** 满足 1 老师 + 3 名不同职业的学生 + 全员准备时开始。 */
	bool TryStartMatch();

	UFUNCTION(BlueprintPure, Category = "IV") bool CanStartMatch() const;

protected:
	static constexpr int32 NumStudentsRequired = 3;
	static constexpr int32 NumPlayersRequired = NumStudentsRequired + 1;

	UPROPERTY(EditDefaultsOnly, Category = "IV") FString MatchMapPath = TEXT("/Game/IVI/Maps/L_Library");
};
