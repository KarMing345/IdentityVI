#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IVNoiseComponent.generated.h"

/** 安静值：跑步累积噪音，满了会向老师暴露位置。仅服务器计算，只复制给本人。 */
UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVNoiseComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVNoiseComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintPure, Category = "IV") float GetNoiseRatio() const { return ReplicatedNoise / 255.f; }

	/** 翻越、推倒书车等一次性噪音。仅服务器。 */
	void AddNoise(float Amount);

private:
	void TickNoise();
	bool IsTeacherNearby() const;

	static constexpr float TickInterval = 0.1f;

	UPROPERTY(Replicated) uint8 ReplicatedNoise = 0;
	float Noise = 0.f;
	FTimerHandle TickTimer;
};
