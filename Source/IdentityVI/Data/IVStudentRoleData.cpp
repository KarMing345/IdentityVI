#include "Data/IVStudentRoleData.h"

#include "Abilities/IVAbilities.h"

UIVRole_Scholar::UIVRole_Scholar()
{
	StudentRole = EIVStudentRole::Scholar;
	DisplayName = FText::FromString(TEXT("Scholar"));
	DecodeRate = 1.15f;
	VaultRate = 0.9f;
	AbilityClass = UIVAbility_Focus::StaticClass();
}

UIVRole_Athlete::UIVRole_Athlete()
{
	StudentRole = EIVStudentRole::Athlete;
	DisplayName = FText::FromString(TEXT("Athlete"));
	DecodeRate = 0.9f;
	VaultRate = 1.15f;
	AbilityClass = UIVAbility_Sprint::StaticClass();
}

UIVRole_Monitor::UIVRole_Monitor()
{
	StudentRole = EIVStudentRole::Monitor;
	DisplayName = FText::FromString(TEXT("Monitor"));
	DecodeRate = 0.95f;
	SupportRate = 1.25f;
	AbilityClass = UIVAbility_Cover::StaticClass();
}

const UIVStudentRoleData& UIVStudentRoleData::GetBuiltIn(EIVStudentRole Role)
{
	switch (Role)
	{
	case EIVStudentRole::Scholar: return *GetDefault<UIVRole_Scholar>();
	case EIVStudentRole::Athlete: return *GetDefault<UIVRole_Athlete>();
	case EIVStudentRole::Monitor: return *GetDefault<UIVRole_Monitor>();
	default: return *GetDefault<UIVStudentRoleData>();
	}
}
