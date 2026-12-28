#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IVAbility.generated.h"

class AIVCharacterBase;
class AIVStudentCharacter;

/**
 * 一个技能 = 一个子类。类本身不保存状态，CD 由 UIVAbilityComponent 管理。
 * 具体技能在 IVAbilities.h。
 */
UCLASS(Abstract, Blueprintable, Const)
class IDENTITYVI_API UIVAbility : public UObject
{
	GENERATED_BODY()

public:
	/** 要选中一名学生才能放；这种技能可以按住瞄准。 */
	virtual bool NeedsTarget() const { return false; }
	/** 瞄准时角色的模型要不要跟着镜头转。 */
	virtual bool TurnsToAim() const { return false; }
	/** 本地预览和服务器都用同一条规则。bAiming = 正在用滑鼠瞄准。 */
	virtual AIVStudentCharacter* FindTarget(const AIVCharacterBase& Character, bool bAiming) const { return nullptr; }
	/** 仅服务器：客户端选的人合不合理。网络延迟会让位置差一点，所以比 FindTarget 宽松。 */
	virtual bool IsTargetAllowed(const AIVCharacterBase& Character, const AIVStudentCharacter& Student) const { return false; }
	/** 仅服务器。NeedsTarget 的技能保证 Target 不为空。 */
	virtual void Activate(AIVCharacterBase& Character, AIVStudentCharacter* Target) const PURE_VIRTUAL(UIVAbility::Activate, );

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IV") FText DisplayName;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "IV") float CooldownSeconds = 30.f;
};
