#pragma once

#include "CoreMinimal.h"
#include "Core/IVTypes.h"
#include "GameFramework/PlayerState.h"
#include "IVPlayerState.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FIVPlayerStateChanged);

/** 结算画面用的个人数据。 */
USTRUCT(BlueprintType)
struct FIVPlayerStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly) int32 TerminalsCompleted = 0;
	UPROPERTY(BlueprintReadOnly) int32 Rescues = 0;
	UPROPERTY(BlueprintReadOnly) int32 Hits = 0;
	UPROPERTY(BlueprintReadOnly) int32 Detentions = 0;
};

UCLASS()
class IDENTITYVI_API AIVPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	/** 无缝切换地图时，把大厅的选择带进对局。 */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UPROPERTY(BlueprintAssignable) FIVPlayerStateChanged OnInfoChanged;

	UFUNCTION(BlueprintPure, Category = "IV") EIVTeam GetTeam() const { return Team; }
	UFUNCTION(BlueprintPure, Category = "IV") EIVStudentRole GetStudentRole() const { return StudentRole; }
	UFUNCTION(BlueprintPure, Category = "IV") bool IsReady() const { return bReady; }
	UFUNCTION(BlueprintPure, Category = "IV") EIVStudentState GetStudentState() const { return StudentState; }
	UFUNCTION(BlueprintPure, Category = "IV") const FIVPlayerStats& GetStats() const { return Stats; }
	/** 已得到的密码，-1 表示未知。只有学生本人的客户端有内容，老师永远是空的。 */
	UFUNCTION(BlueprintPure, Category = "IV") const TArray<int32>& GetRevealedDigits() const { return RevealedDigits; }

	// ---- 以下仅服务器调用 ----
	void SetTeamAndRole(EIVTeam InTeam, EIVStudentRole InRole);
	void SetReady(bool bInReady);
	void SetStudentState(EIVStudentState InState);
	void InitDigits(int32 Count);
	void RevealDigit(int32 Index, int32 Digit);
	FIVPlayerStats& EditStats() { return Stats; }

private:
	UFUNCTION() void OnRep_Info();

	UPROPERTY(ReplicatedUsing = OnRep_Info) EIVTeam Team = EIVTeam::None;
	UPROPERTY(ReplicatedUsing = OnRep_Info) EIVStudentRole StudentRole = EIVStudentRole::None;
	UPROPERTY(ReplicatedUsing = OnRep_Info) bool bReady = false;
	/** 角色状态的副本，角色销毁后 UI 仍能显示。真正的状态在 UIVStudentStatusComponent。 */
	UPROPERTY(ReplicatedUsing = OnRep_Info) EIVStudentState StudentState = EIVStudentState::Healthy;
	UPROPERTY(ReplicatedUsing = OnRep_Info) FIVPlayerStats Stats;
	UPROPERTY(ReplicatedUsing = OnRep_Info) TArray<int32> RevealedDigits;
};
