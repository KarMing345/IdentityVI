#include "Data/IVMatchConfig.h"

#include "Core/IVGameState.h"
#include "Engine/World.h"

const UIVMatchConfig& UIVMatchConfig::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const AIVGameState* GameState = World ? World->GetGameState<AIVGameState>() : nullptr;
	if (GameState && GameState->GetMatchConfig())
	{
		return *GameState->GetMatchConfig();
	}
	return *GetDefault<UIVMatchConfig>();
}
