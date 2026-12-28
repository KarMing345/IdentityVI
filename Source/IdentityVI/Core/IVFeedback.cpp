#include "Core/IVFeedback.h"

#include "Animation/IVAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{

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

	void PlayAction(const ACharacter& Character, FName Name, bool bFullBody, float Seconds)
	{
		if (UIVAnimInstance* Anim = Cast<UIVAnimInstance>(Character.GetMesh()->GetAnimInstance()))
		{
			Anim->PlayAction(Name, bFullBody, Seconds);
		}
	}

	void FreezeAction(const ACharacter& Character, float Seconds)
	{
		if (UIVAnimInstance* Anim = Cast<UIVAnimInstance>(Character.GetMesh()->GetAnimInstance()))
		{
			Anim->FreezeAction(Seconds);
		}
	}

	void StopAction(const ACharacter& Character)
	{
		if (UIVAnimInstance* Anim = Cast<UIVAnimInstance>(Character.GetMesh()->GetAnimInstance()))
		{
			Anim->StopAction();
		}
	}

	UMaterialInterface* LoadMaterial(FName Name)
	{
		return LoadAsset<UMaterialInterface>(TEXT("/Game/IVI/Art/MI_") + Name.ToString());
	}

	UStaticMesh* LoadMesh(const TCHAR* Name)
	{
		return LoadAsset<UStaticMesh>(FString(TEXT("/Game/IVI/Art/Meshes/SM_")) + Name);
	}
}
