#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UMaterialInterface;
class UStaticMesh;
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

	/** 打中的一瞬间，动作停顿一下。 */
	void FreezeAction(const ACharacter& Character, float Seconds);
	/** 播放一次 /Game/IVI/Anims/A_<Name>；基础动作由 UIVAnimInstance 自己选。Seconds > 0 时把动作调整到刚好这么长。 */
	void PlayAction(const ACharacter& Character, FName Name, bool bFullBody = false, float Seconds = 0.f);
	void StopAction(const ACharacter& Character);

	/** Name 对应 /Game/IVI/Art/MI_<Name>。 */
	UMaterialInterface* LoadMaterial(FName Name);
	/** Name 对应 /Game/IVI/Art/Meshes/SM_<Name>。 */
	UStaticMesh* LoadMesh(const TCHAR* Name);
}
