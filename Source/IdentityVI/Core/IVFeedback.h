#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UMaterialInterface;
class USoundBase;

/**
 * 音效、动作、材质的读取入口。资源找不到时只是没有表现，不影响规则。
 * 这些资源按名字读取，所以 DefaultGame.ini 里要保留 DirectoriesToAlwaysCook。
 */
namespace IVFeedback
{
	/** Name 对应 /Game/IVI/Audio/S_<Name>。 */
	USoundBase* LoadSound(const TCHAR* Name);
	void Play2D(const UObject* WorldContext, const TCHAR* Name, float Volume = 1.f);
	void PlayAt(const AActor& Source, const TCHAR* Name, float Radius = 2000.f, float Volume = 1.f);

	/** Path 相对于 /Game/Characters/Mannequins/Anims/。bHold = 停在最后一帧。 */
	void PlayAnim(const ACharacter& Character, const TCHAR* Path, float Rate = 1.f, bool bHold = false);
	void StopAnim(const ACharacter& Character);

	/** Name 对应 /Game/IVI/Art/MI_<Name>。 */
	UMaterialInterface* LoadMaterial(FName Name);
}
