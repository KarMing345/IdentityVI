#pragma once

#include "CoreMinimal.h"
#include "Core/IVMaps.h"
#include "Core/IVTypes.h"
#include "GameFramework/GameStateBase.h"
#include "IVLobbyGameState.generated.h"

class AIVPlayerState;

/** 大厅里所有人都能看到的信息。能否开始由同一个函数判断，服务器和 UI 结论一致。 */
UCLASS()
class IDENTITYVI_API AIVLobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	static constexpr int32 MaxPlayers = 4;
	static constexpr int32 MinTestPlayers = 2;

	/** 正式规则是 4；人手不够测试时房主可以调低。 */
	UFUNCTION(BlueprintPure, Category = "IV") int32 GetRequiredPlayers() const { return RequiredPlayers; }
	void SetRequiredPlayers(int32 Count) { RequiredPlayers = FMath::Clamp(Count, MinTestPlayers, MaxPlayers); }

	/** 这一局用哪张地图：IVMaps::All 的下标，房主选。 */
	int32 GetMapIndex() const { return MapIndex; }
	void SetMapIndex(int32 Index) { MapIndex = FMath::Clamp(Index, 0, IVMaps::Num - 1); }

	/** 占用这个位置的玩家；老师的 StudentRole 传 None。 */
	const AIVPlayerState* FindOccupant(EIVTeam Team, EIVStudentRole StudentRole) const;

	/** 还不能开始的原因；空字符串 = 可以开始。 */
	FString GetStartBlocker() const;

private:
	UPROPERTY(Replicated) int32 RequiredPlayers = MaxPlayers;
	UPROPERTY(Replicated) int32 MapIndex = IVMaps::Default;
};
