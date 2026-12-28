#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "IVMatchConfig.generated.h"

/**
 * GDD 里的全部通用数值。默认值就是 GDD 的首轮数值，
 * 所以在编辑器里建 DA_MatchConfig 之前，游戏也能直接用类默认值运行。
 * 长度单位是厘米（1 m = 100），时间单位是秒。
 */
UCLASS(BlueprintType)
class IDENTITYVI_API UIVMatchConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** 取得当前对局的配置；GameState 还没到时返回类默认值，永远不为空。 */
	static const UIVMatchConfig& Get(const UObject* WorldContext);

	// ---- 对局 ----
	/** 开场镜头绕角色一圈的时间，结束后马上能动。老师的长一点，学生先跑。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float StudentIntroSeconds = 4.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float TeacherIntroSeconds = 7.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float MatchSeconds = 720.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float ResultSeconds = 15.f;

	/** 斩杀镜头和椅子淘汰镜头的长度，和 Tools/Art/moves.py 的 FINISHER、COLLAPSE 一致。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float FinisherSeconds = 7.3f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match") float ChairCollapseSeconds = 4.5f;

	// ---- 电脑 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Terminal") int32 TerminalCount = 6;
	/** 修好几台就够，也是密码的位数；够了以后，剩下的电脑自动关掉。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Terminal") int32 TerminalsNeeded = 4;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Terminal") float TerminalMinDistance = 1400.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Terminal") float DecodeSeconds = 80.f;
	/** 同修人数 1、2、3 时，每个人的效率。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Terminal") TArray<float> CoopEfficiency = { 1.f, 0.8f, 0.7f };

	// ---- 校准 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationMinInterval = 8.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationMaxInterval = 14.f;
	/** 指针走完全程的时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationSeconds = 1.6f;
	/** 判定区占全程的比例。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationZoneSize = 0.16f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationPerfectBonus = 0.02f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationFailPenalty = 0.03f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationPauseSeconds = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Calibration") float CalibrationRevealSeconds = 4.f;

	// ---- 出口 ----
	/** 集齐多少位密码后键盘通电。改成比 TerminalsNeeded 少 1 即允许学生猜最后一位（见 GDD 第 11 节）。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") int32 MinDigitsToAttempt = 4;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") float SecondsPerDigit = 2.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") float WrongDigitLockSeconds = 3.f;
	/** 0 = 按一次 E 立刻逃脱。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") float VentEscapeSeconds = 0.f;
	/** 修好几台后通风口出现（关着）；只剩一名学生时才打开。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") int32 VentMinTerminals = 2;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") float VentCloseSeconds = 2.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Exit") float VentReopenSeconds = 30.f;

	// ---- 学生 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StudentRunSpeed = 400.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StudentCrouchSpeed = 180.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StudentCrawlSpeed = 50.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float HitBoostMultiplier = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float HitBoostSeconds = 2.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float HealSeconds = 15.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float DownedSeconds = 120.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StruggleSeconds = 15.f;
	/** 被抱着时，左右轮流按 A / D 每一下增加的挣脱进度；不按也会在 StruggleSeconds 后挣脱。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StruggleTapGain = 0.01f;
	/** 学生挣脱后，老师僵直多久。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float StruggleStaggerSeconds = 2.5f;
	/** 倒地后静止不动，从 0 自我恢复到上限所需的时间。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float SelfRecoverSeconds = 30.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Student") float SelfRecoverMax = 0.9f;

	// ---- 留堂 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float DetentionSeconds = 60.f;
	/** 第二次上椅从这里开始算；第一次超过它才获救，则第二次直接淘汰。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float DetentionHalfSeconds = 30.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float RescueSeconds = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float RescueInvulnerableSeconds = 3.f;
	/** 老师在椅子旁边这个范围内时，留堂时间走得很慢。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float CampRadius = 600.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Detention") float CampTimeScale = 0.2f;

	// ---- 老师 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float TeacherSpeed = 460.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float TeacherCarrySpeed = 420.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackRange = 220.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackRadius = 45.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackWindup = 0.35f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackHitRecovery = 2.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackMissRecovery = 1.5f;
	/** 挥空以后的移速倍率。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float AttackMissSpeed = 0.4f;
	/** 按住左键多久算蓄力攻击；蓄满后最多再拿着 ChargeHoldSeconds 就会自动挥出。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float ChargeSeconds = 0.8f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float ChargeHoldSeconds = 1.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float ChargedAttackRange = 255.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float ChargedMissRecovery = 2.5f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float HeartbeatRadius = 2000.f;
	/** 放学铃：密码集齐后老师短时间加速。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float BellSpeedMultiplier = 1.05f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teacher") float BellSeconds = 45.f;

	// ---- 安静值 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseMax = 100.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseRunPerSecond = 8.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseDecayPerSecond = 12.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseVault = 15.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseCart = 25.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseSuppressRadius = 1200.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Noise") float NoiseRevealSeconds = 2.f;

	// ---- 道具 ----
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float CartDropSeconds = 0.6f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float CartBreakSeconds = 2.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float CartStunSeconds = 2.f;
	/** 整个翻越动作的时间；期间一直会被打中。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float StudentVaultSeconds = 0.9f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float TeacherVaultSeconds = 1.6f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") int32 VaultRepeatLimit = 3;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Props") float VaultBlockSeconds = 20.f;
};
