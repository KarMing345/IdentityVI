#pragma once

#include "Animation/AnimInstance.h"
#include "CoreMinimal.h"
#include "IVAnimInstance.generated.h"

class AIVCharacterBase;
class AIVComputerTerminal;
class UAnimSequence;

/** 一个正在播放的动作。 */
struct FIVAnimLayer
{
	const UAnimSequence* Sequence = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	bool bLoop = true;
};

/**
 * 角色动作：全部是自己做的 /Game/IVI/Anims/A_<Name>（由 Tools/Art/moves.py 生成），不用动画蓝图。
 * 每个客户端根据已经复制的状态自己选动作，只是表现，不影响规则。
 *   基础动作（站、跑、破解……） → 抱人或蓄力时的上半身 → 一次性动作（攻击、受击……） → 转弯和加减速时倾斜、头看向镜头方向
 */
UCLASS()
class IDENTITYVI_API UIVAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** 播放一次。移动时只动上半身，除非 bFullBody。 */
	void PlayAction(FName Name, bool bFullBody = false, float Seconds = 0.f);
	void StopAction();
	/** 一次性动作暂停一小会儿（打击感）。 */
	void FreezeAction(float Seconds) { FreezeLeft = Seconds; }
	/** 目前的基础动作，给自动测试看。 */
	FName GetBaseName() const { return BaseName; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	FName ChooseBase(const AIVCharacterBase& Character, float Speed) const;
	UAnimSequence* Find(FName Name);
	/** 跟着镜头走的动作（开场、斩杀、椅子淘汰）现在播到第几秒；其他动作返回负数。 */
	float GetSceneTime(const AIVCharacterBase& Character) const;
	void UpdateLean(const AIVCharacterBase& Character, float Speed, float DeltaSeconds);
	void UpdateExtras(const AIVCharacterBase& Character, float Speed, float DeltaSeconds);

	UPROPERTY(Transient) TMap<FName, TObjectPtr<UAnimSequence>> Loaded;

	FName BaseName;
	/** 后面的盖在前面的上面；最上面的完全淡入后，下面的就移除。 */
	TArray<FIVAnimLayer> Base;
	FIVAnimLayer Carry;
	FIVAnimLayer Action;
	float ActionRate = 1.f;
	bool bActionFullBody = false;
	bool bActionStopping = false;
	/** 1 = 站着不动，一次性动作可以用到腿。 */
	float Still = 1.f;
	float FreezeLeft = 0.f;

	/** 度。Lean：X = 前后（正 = 后仰），Y = 左右（正 = 向右）；Look：X = 抬头，Y = 向右看。 */
	FVector2f Lean = FVector2f::ZeroVector;
	FVector2f Look = FVector2f::ZeroVector;
	float LastYaw = 0.f;
	float LastSpeed = 0.f;

	/** 站久了会东张西望。 */
	float IdleSeconds = 0.f;
	float NextLookAround = 7.f;
	bool bLookingAround = false;
	bool bWasCarrying = false;
	TWeakObjectPtr<const AIVComputerTerminal> LastTerminal;
	float SinceHack = 10.f;
};
