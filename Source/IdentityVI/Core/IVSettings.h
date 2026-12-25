#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "IVSettings.generated.h"

class UAudioComponent;

/** 玩家自己的偏好，存在本机的 GameUserSettings。只影响本机，不影响规则。 */
UCLASS(Config = GameUserSettings)
class IDENTITYVI_API UIVSettings : public UObject
{
	GENERATED_BODY()

public:
	static UIVSettings& Get() { return *GetMutableDefault<UIVSettings>(); }

	UPROPERTY(Config) float Volume = 0.8f;
	UPROPERTY(Config) float Music = 0.5f;
	UPROPERTY(Config) float MouseSpeed = 1.f;

	/** 进入地图时调用：套用音量，并播放循环的背景音乐（Name 对应 /Game/IVI/Audio/S_<Name>）。 */
	void StartMap(UWorld* World, const TCHAR* MusicName, float Loudness = 1.f);

	void ChangeVolume(UWorld* World, float Delta);
	void ChangeMusic(UWorld* World, float Delta);
	void ChangeMouseSpeed(float Delta);

	static FString GetQualityName();
	static void ChangeQuality(int32 Direction);
	static bool IsFullscreen();
	static void ToggleFullscreen();

private:
	void ApplyVolume(UWorld* World) const;

	TWeakObjectPtr<UAudioComponent> MusicPlayer;
	float MusicLoudness = 1.f;
};
