#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IVAbility.generated.h"

class AIVCharacterBase;

/**
 * 一个技能 = 一个子类。类本身不保存状态，CD 由 UIVAbilityComponent 管理。
 * 具体技能（点名、不准跑、专注、冲刺、掩护）在 M5 加入。
 */
UCLASS(Abstract, Blueprintable, Const)
class IDENTITYVI_API UIVAbility : public UObject
{
	GENERATED_BODY()

public:
	/** 额外条件；CD 与角色能否行动已由组件检查。 */
	virtual bool CanActivate(const AIVCharacterBase& Character) const { return true; }
	/** 仅服务器。 */
	virtual void Activate(AIVCharacterBase& Character) const PURE_VIRTUAL(UIVAbility::Activate, );

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IV") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IV") float CooldownSeconds = 30.f;
};
