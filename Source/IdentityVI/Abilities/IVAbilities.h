#pragma once

#include "Abilities/IVAbility.h"
#include "CoreMinimal.h"
#include "IVAbilities.generated.h"

class AIVStudentCharacter;

/** 老师：暴露范围内正在站立移动的学生。 */
UCLASS()
class UIVAbility_RollCall : public UIVAbility
{
	GENERATED_BODY()

public:
	UIVAbility_RollCall();
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") float Radius = 2500.f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float RevealSeconds = 3.f;
};

/** 老师："不准跑！"，减速面前扇形里的一名学生。方向是老师模型的朝向；按住瞄准时模型跟着镜头转。 */
UCLASS()
class UIVAbility_NoRunning : public UIVAbility
{
	GENERATED_BODY()

public:
	UIVAbility_NoRunning();
	virtual bool TurnsToAim() const override { return true; }
	virtual bool NeedsTarget() const override { return true; }
	virtual AIVStudentCharacter* FindTarget(const AIVCharacterBase& Character, bool bAiming) const override;
	virtual bool IsTargetAllowed(const AIVCharacterBase& Character, const AIVStudentCharacter& Student) const override;
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") float Range = 1200.f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float HalfAngleDegrees = 15.f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float SpeedMultiplier = 0.65f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float Seconds = 2.f;
};

/** 学霸：接下来几次校准的判定区放大一倍。 */
UCLASS()
class UIVAbility_Focus : public UIVAbility
{
	GENERATED_BODY()

public:
	UIVAbility_Focus();
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") int32 Charges = 3;
};

/** 体育生：短时间加速。 */
UCLASS()
class UIVAbility_Sprint : public UIVAbility
{
	GENERATED_BODY()

public:
	UIVAbility_Sprint();
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") float SpeedMultiplier = 1.3f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float Seconds = 3.f;
};

/** 班长：给一名队友加速：短按是最近的，按住可以自己选。 */
UCLASS()
class UIVAbility_Cover : public UIVAbility
{
	GENERATED_BODY()

public:
	UIVAbility_Cover();
	virtual bool NeedsTarget() const override { return true; }
	virtual AIVStudentCharacter* FindTarget(const AIVCharacterBase& Character, bool bAiming) const override;
	virtual bool IsTargetAllowed(const AIVCharacterBase& Character, const AIVStudentCharacter& Student) const override;
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const override;

	UPROPERTY(EditDefaultsOnly, Category = "IV") float Radius = 800.f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float SpeedMultiplier = 1.2f;
	UPROPERTY(EditDefaultsOnly, Category = "IV") float Seconds = 3.f;
};
