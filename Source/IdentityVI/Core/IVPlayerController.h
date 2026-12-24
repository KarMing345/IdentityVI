#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/PlayerController.h"
#include "IVPlayerController.generated.h"

class UIVHUDWidget;

/** 老师画面上的一个暴露点。 */
USTRUCT()
struct FIVRevealMarker
{
	GENERATED_BODY()

	FVector Location = FVector::ZeroVector;
	double EndTime = 0.0;
	EIVRevealReason Reason = EIVRevealReason::Noise;
};

UCLASS()
class IDENTITYVI_API AIVPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	const TArray<FIVRevealMarker>& GetRevealMarkers() const { return RevealMarkers; }

	/** 大厅：选择阵营与职业。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerChooseTeam(EIVTeam Team, EIVStudentRole StudentRole);

	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerSetReady(bool bReady);

	/** 只有房主有效。 */
	UFUNCTION(Server, Reliable, BlueprintCallable, Category = "IV|Lobby")
	void ServerStartMatch();

	/** 只发给老师：在 Seconds 秒内标出一个位置。 */
	UFUNCTION(Client, Reliable)
	void ClientRevealLocation(FVector Location, float Seconds, EIVRevealReason Reason);

protected:
	UFUNCTION(BlueprintImplementableEvent, Category = "IV")
	void OnLocationRevealed(FVector Location, float Seconds, EIVRevealReason Reason);

	UPROPERTY(EditDefaultsOnly, Category = "IV") TSubclassOf<UIVHUDWidget> HUDWidgetClass;
	UPROPERTY(BlueprintReadOnly, Category = "IV") TObjectPtr<UIVHUDWidget> HUDWidget;

private:
	void SubmitDigit(FKey Key);

	TArray<FIVRevealMarker> RevealMarkers;
};
