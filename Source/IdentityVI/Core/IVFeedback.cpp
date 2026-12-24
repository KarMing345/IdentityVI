#include "Core/IVFeedback.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	const FName AnimSlot(TEXT("DefaultSlot"));

	template <typename AssetType>
	AssetType* LoadAsset(const FString& Package)
	{
		return LoadObject<AssetType>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package)));
	}
}

namespace IVFeedback
{
	USoundBase* LoadSound(const TCHAR* Name)
	{
		return LoadAsset<USoundBase>(FString(TEXT("/Game/IVI/Audio/S_")) + Name);
	}

	void Play2D(const UObject* WorldContext, const TCHAR* Name, float Volume)
	{
		if (USoundBase* Sound = LoadSound(Name))
		{
			UGameplayStatics::PlaySound2D(WorldContext, Sound, Volume);
		}
	}

	void PlayAt(const AActor& Source, const TCHAR* Name, float Radius, float Volume)
	{
		USoundBase* Sound = LoadSound(Name);
		if (!Sound)
		{
			return;
		}
		USoundAttenuation* Attenuation = NewObject<USoundAttenuation>(GetTransientPackage());
		Attenuation->Attenuation.AttenuationShapeExtents = FVector(150.0, 0.0, 0.0);
		Attenuation->Attenuation.FalloffDistance = Radius;
		UGameplayStatics::PlaySoundAtLocation(&Source, Sound, Source.GetActorLocation(), FRotator::ZeroRotator, Volume, 1.f, 0.f, Attenuation);
	}

	void PlayAnim(const ACharacter& Character, const TCHAR* Path, float Rate, bool bHold)
	{
		UAnimInstance* Anim = Character.GetMesh()->GetAnimInstance();
		UAnimSequence* Sequence = LoadAsset<UAnimSequence>(FString(TEXT("/Game/Characters/Mannequins/Anims/")) + Path);
		if (!Anim || !Sequence)
		{
			return;
		}
		// 动作只是表现，位移完全由规则决定
		Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
		UAnimMontage* Montage = Anim->PlaySlotAnimationAsDynamicMontage(Sequence, AnimSlot, 0.15f, 0.25f, Rate);
		if (Montage && bHold)
		{
			Montage->bEnableAutoBlendOut = false;
		}
	}

	void StopAnim(const ACharacter& Character)
	{
		if (UAnimInstance* Anim = Character.GetMesh()->GetAnimInstance())
		{
			Anim->StopSlotAnimation(0.25f, AnimSlot);
		}
	}

	UMaterialInterface* LoadMaterial(FName Name)
	{
		return LoadAsset<UMaterialInterface>(TEXT("/Game/IVI/Art/MI_") + Name.ToString());
	}
}
