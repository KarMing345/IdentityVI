#pragma once

#include "Components/ActorComponent.h"
#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "IVStudentStatusComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FIVStudentStateSignature, EIVStudentState, OldState, EIVStudentState, NewState);

/** 学生状态机。改变状态只有一个入口：服务器上的 TrySetState。 */
UCLASS(ClassGroup = (IV))
class IDENTITYVI_API UIVStudentStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIVStudentStatusComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** 服务器与客户端都会触发。 */
	UPROPERTY(BlueprintAssignable) FIVStudentStateSignature OnStateChanged;

	UFUNCTION(BlueprintPure, Category = "IV") EIVStudentState GetState() const { return State; }
	bool IsActive() const { return IV::IsActiveState(State); }
	/** 留堂进度 0–1。 */
	UFUNCTION(BlueprintPure, Category = "IV") float GetDetentionProgress() const { return ReplicatedDetention / 255.f; }

	/** 挣脱进度 0–1，只在被抱着时有意义。 */
	float GetStruggle() const { return ReplicatedStruggle / 255.f; }
	/** 本人按 A（false）或 D（true）；要左右轮流按才算。 */
	UFUNCTION(Server, Reliable) void ServerStruggle(bool bRight);

	/** 纯函数，方便单独测试。 */
	static bool IsTransitionAllowed(EIVStudentState From, EIVStudentState To);

	// ---- 仅服务器 ----
	bool TrySetState(EIVStudentState NewState);
	/** 最近一次倒地的时刻。 */
	double GetDownedTime() const { return DownedTime; }
	/** 老师击中。返回是否有效（无敌或已倒地时无效）。 */
	bool ApplyHit();
	/** 刚被放上椅子时调用；按上椅次数决定起始秒数，或直接淘汰。 */
	void BeginDetention();
	/** 椅子定时调用；时间到会自动淘汰。 */
	void AdvanceDetention(float Seconds);
	void SetInvulnerableFor(float Seconds);

private:
	UFUNCTION() void OnRep_State(EIVStudentState OldState);
	void HandleTimeout();
	void TickStruggle();
	void AddStruggle(float Amount);
	void SetDetentionSeconds(float Seconds);

	UPROPERTY(ReplicatedUsing = OnRep_State) EIVStudentState State = EIVStudentState::Healthy;
	UPROPERTY(Replicated) uint8 ReplicatedDetention = 0;

	UPROPERTY(Replicated) uint8 ReplicatedStruggle = 0;
	float Struggle = 0.f;
	bool bLastRight = false;
	bool bHasTapped = false;
	double LastTapTime = 0.0;

	float DetainedSeconds = 0.f;
	int32 DetentionCount = 0;
	double InvulnerableUntil = 0.0;
	double DownedTime = 0.0;
	/** 倒地淘汰的倒数与挣脱的进度共用：两个状态互斥。 */
	FTimerHandle StateTimer;
};
