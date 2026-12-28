#pragma once

class UWorld;

namespace IVEditorPlay
{
	// Zero outside a multiplayer PIE session. A lobby's explicit match size takes priority.
	int PlayerCount(const UWorld* World);
}
