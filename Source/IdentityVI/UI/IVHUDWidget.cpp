#include "UI/IVHUDWidget.h"

#include "Core/IVGameState.h"
#include "Core/IVPlayerState.h"
#include "Engine/World.h"

AIVGameState* UIVHUDWidget::GetMatchState() const
{
	return GetWorld() ? GetWorld()->GetGameState<AIVGameState>() : nullptr;
}

AIVPlayerState* UIVHUDWidget::GetOwnState() const
{
	return GetOwningPlayerState<AIVPlayerState>();
}

FText UIVHUDWidget::GetPasswordText() const
{
	const AIVPlayerState* State = GetOwnState();
	if (!State)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::JoinBy(State->GetRevealedDigits(), TEXT(" "), [](int32 Digit)
	{
		return Digit == INDEX_NONE ? FString(TEXT("_")) : FString::FromInt(Digit);
	}));
}

FText UIVHUDWidget::GetRemainingTimeText() const
{
	const AIVGameState* State = GetMatchState();
	const int32 Seconds = State ? FMath::CeilToInt32(State->GetRemainingSeconds()) : 0;
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60));
}
