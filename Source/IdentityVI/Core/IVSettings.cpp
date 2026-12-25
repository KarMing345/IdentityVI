#include "Core/IVSettings.h"

#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Core/IVFeedback.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	float Silent(float Value) { return FMath::Max(Value, 0.0001f); }	// 倍率为 0 的声音会被停掉，之后调大也不会恢复
}

void UIVSettings::StartMap(UWorld* World, const TCHAR* MusicName, float Loudness)
{
	ApplyVolume(World);
	MusicLoudness = Loudness;
	MusicPlayer = UGameplayStatics::SpawnSound2D(World, IVFeedback::LoadSound(MusicName), Silent(Music * Loudness));
}

void UIVSettings::ApplyVolume(UWorld* World) const
{
	if (FAudioDevice* Device = World ? World->GetAudioDeviceRaw() : nullptr)
	{
		Device->SetTransientPrimaryVolume(Volume);
	}
}

void UIVSettings::ChangeVolume(UWorld* World, float Delta)
{
	Volume = FMath::Clamp(Volume + Delta, 0.f, 1.f);
	ApplyVolume(World);
	SaveConfig();
}

void UIVSettings::ChangeMusic(UWorld* World, float Delta)
{
	Music = FMath::Clamp(Music + Delta, 0.f, 1.f);
	if (UAudioComponent* Player = MusicPlayer.Get())
	{
		Player->SetVolumeMultiplier(Silent(Music * MusicLoudness));
	}
	SaveConfig();
}

void UIVSettings::ChangeMouseSpeed(float Delta)
{
	MouseSpeed = FMath::Clamp(MouseSpeed + Delta, 0.2f, 3.f);
	SaveConfig();
}

FString UIVSettings::GetQualityName()
{
	static const TCHAR* Names[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Best") };
	const int32 Level = GEngine->GetGameUserSettings()->GetOverallScalabilityLevel();
	return Level >= 0 ? Names[FMath::Min(Level, 3)] : TEXT("Custom");
}

void UIVSettings::ChangeQuality(int32 Direction)
{
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	const int32 Level = Settings->GetOverallScalabilityLevel();
	Settings->SetOverallScalabilityLevel(FMath::Clamp((Level < 0 ? 2 : Level) + Direction, 0, 3));
	Settings->ApplySettings(false);
}

bool UIVSettings::IsFullscreen()
{
	return GEngine->GetGameUserSettings()->GetFullscreenMode() != EWindowMode::Windowed;
}

void UIVSettings::ToggleFullscreen()
{
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	const bool bToWindow = IsFullscreen();
	Settings->SetFullscreenMode(bToWindow ? EWindowMode::Windowed : EWindowMode::WindowedFullscreen);
	Settings->SetScreenResolution(bToWindow ? FIntPoint(1280, 720) : Settings->GetDesktopResolution());
	Settings->ApplySettings(false);
}
