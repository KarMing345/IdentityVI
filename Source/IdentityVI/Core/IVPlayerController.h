#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/PlayerController.h"
#include "IVPlayerController.generated.h"

class AIVStudentCharacter;
class UIVHUDWidget;
class UIVLeaveWidget;

/** 老师画面上的一个暴露点。 */
USTRUCT()
struct FIVRevealMarker
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	double EndTime = 0.0;
	EIVRevealReason Reason = EIVRevealReason::Noise;
	/** 点名找到的学生：标记跟着人走。其他原因为空。 */
	TWeakObjectPtr<AIVStudentCharacter> Who;
};

UCLASS()
class IDENTITYVI_API AIVPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AIVPlayerController();
	virtual void BeginPlay() override;
	virtual void PawnLeavingGame() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;

	const TArray<FIVRevealMarker>& GetRevealMarkers() const { return RevealMarkers; }

	/** 大厅：选择阵营与职业。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerChooseTeam(EIVTeam Team, EIVStudentRole StudentRole);

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerSetReady(bool bReady);

	/** 只有房主有效。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerStartMatch();

	/** 只有房主有效：人手不够时调低开局人数。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerSetRequiredPlayers(int32 Count);

	/** 只有房主有效：选地图（IVMaps::All 的下标）。 */
	UFUNCTION(Server, Reliable)
	void ServerSetMap(int32 Index);

	/** 对局中按 Esc / F10：显示或关闭"离开"菜单。 */
	void ToggleLeaveMenu();

	/** 只发给老师：在 Seconds 秒内标出一个位置。 */
	UFUNCTION(Client, Reliable)
	void ClientRevealLocation(FVector Location, float Seconds, EIVRevealReason Reason, AIVStudentCharacter* Who);

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "IV")
	void OnLocationRevealed(FVector Location, float Seconds, EIVRevealReason Reason);

	UPROPERTY(EditDefaultsOnly, Category = "IV") TSubclassOf<UIVHUDWidget> HUDWidgetClass;
	UPROPERTY(BlueprintReadOnly, Category = "IV") TObjectPtr<UIVHUDWidget> HUDWidget;

private:
	void SubmitDigit(FKey Key);
	void UpdateSpectating(bool bNext);

	UPROPERTY() TObjectPtr<UIVLeaveWidget> LeaveWidget;

	TArray<FIVRevealMarker> RevealMarkers;
};
