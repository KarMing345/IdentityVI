#pragma once

#include "Core/IVTypes.h"
#include "CoreMinimal.h"
#include "Interactables/IVInteractable.h"
#include "IVDetentionChair.generated.h"

class AIVStudentCharacter;

/** 留堂椅。老师按下放人，学生长按救人。 */
UCLASS()
class IDENTITYVI_API AIVDetentionChair : public AIVInteractable
{
	GENERATED_BODY()

public:
	/** 老师就在旁边，留堂时间走得很慢。所有客户端都能算。 */
	bool IsTeacherNear() const;

	AIVDetentionChair();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintPure, Category = "IV") AIVStudentCharacter* GetOccupant() const { return Occupant; }

	virtual bool CanInteract(const AIVCharacterBase& Character) const override;
	virtual float GetInteractSeconds(const AIVCharacterBase& Character) const override;
	virtual float GetWorkRate(const AIVCharacterBase& Character, int32 NumParticipants) const override;
	virtual void OnInteractCompleted(const TArray<AIVCharacterBase*>& Participants) override;

private:
	UFUNCTION() void OnRep_Occupant();
	UFUNCTION() void HandleOccupantStateChanged(EIVStudentState OldState, EIVStudentState NewState);
	UFUNCTION() void HandleOccupantDestroyed(AActor* DestroyedActor);
	void Seat(AIVStudentCharacter& Student);
	void Vacate();
	void TickDetention();

	static constexpr float TickInterval = 0.1f;

	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> SeatPoint;
	UPROPERTY(VisibleAnywhere, Category = "IV") TObjectPtr<USceneComponent> ExitPoint;

	UPROPERTY(ReplicatedUsing = OnRep_Occupant) TObjectPtr<AIVStudentCharacter> Occupant;
	FTimerHandle TickTimer;
};
