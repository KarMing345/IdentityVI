#pragma once

#include "CoreMinimal.h"
#include "IVTypes.generated.h"

IDENTITYVI_API DECLARE_LOG_CATEGORY_EXTERN(LogIV, Log, All);

UENUM(BlueprintType)
enum class EIVTeam : uint8
{
	None,
	Teacher,
	Student
};

UENUM(BlueprintType)
enum class EIVStudentRole : uint8
{
	None,
	Scholar,	// 学霸
	Athlete,	// 体育生
	Monitor		// 班长
};

UENUM(BlueprintType)
enum class EIVMatchPhase : uint8
{
	WaitingForPlayers,
	Preparing,
	Decoding,
	ExitPowered,
	Closing,		// 最后的镜头：斩杀，或椅子上最后的学生晕倒。之后才是结算
	Finished
};

UENUM(BlueprintType)
enum class EIVMatchResult : uint8
{
	None,
	TeacherPerfect,	// 0 人逃脱
	TeacherWin,		// 1 人逃脱
	StudentWin,		// 2 人逃脱
	StudentPerfect,	// 3 人逃脱
	Aborted			// 老师掉线，对局无效
};

UENUM(BlueprintType)
enum class EIVStudentState : uint8
{
	Healthy,
	Warned,
	Downed,
	Carried,
	Detained,
	Escaped,
	Eliminated
};

/** 为什么向老师暴露一个位置，UI 用它决定图标。 */
UENUM(BlueprintType)
enum class EIVRevealReason : uint8
{
	Noise,
	CalibrationFailed,
	WrongPassword,
	RollCall
};

/** 互动用哪个按键。 */
UENUM()
enum class EIVInteractKey : uint8
{
	Any,
	Use,	// E
	Hold,	// 按住鼠标左键：破解、开门。松手或移动就断
	Jump	// 空格：学生翻越、推架子
};

/** 为什么移速变了。动作和特效都看它。 */
UENUM()
enum class EIVSpeedReason : uint8
{
	Held,		// 开局等待、打中人以后的硬直
	Recover,	// 挥空：走得慢，也不能做别的
	Dizzy,		// 被架子砸晕
	Stagger,	// 学生挣脱
	HitBoost,	// 学生被打中后的加速
	Slowed,		// 被"不准跑"点中
	Sprint,
	Cover
};

UENUM()
enum class EIVCalibrationResult : uint8
{
	None,
	Perfect,
	Normal,
	Failed
};

namespace IV
{
	/** 能自由行动（正常 / 受警告）。 */
	inline bool IsActiveState(EIVStudentState State)
	{
		return State == EIVStudentState::Healthy || State == EIVStudentState::Warned;
	}

	/** 本局已经结束（逃脱 / 淘汰）。 */
	inline bool IsFinalState(EIVStudentState State)
	{
		return State == EIVStudentState::Escaped || State == EIVStudentState::Eliminated;
	}
}
