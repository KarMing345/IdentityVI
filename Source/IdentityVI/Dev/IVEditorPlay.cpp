#include "Dev/IVEditorPlay.h"

#if WITH_EDITOR
#include "Editor.h"
#include "Engine/World.h"
#include "Settings/LevelEditorPlaySettings.h"
#endif

int IVEditorPlay::PlayerCount(const UWorld* World)
{
#if WITH_EDITOR
	if (World && World->WorldType == EWorldType::PIE && GEditor)
	{
		const auto Session = GEditor->GetPlayInEditorSessionInfo();
		const ULevelEditorPlaySettings* Settings = Session ? Session->OriginalRequestParams.EditorPlaySettings.Get() : nullptr;
		if (!Settings)
		{
			Settings = GetDefault<ULevelEditorPlaySettings>();
		}
		EPlayNetMode Mode;
		int32 Count;
		Settings->GetPlayNetMode(Mode);
		Settings->GetPlayNumberOfClients(Count);
		if (Mode == PIE_ListenServer && Count >= 2)
		{
			return FMath::Min(Count, 4);
		}
	}
#endif
	return 0;
}
