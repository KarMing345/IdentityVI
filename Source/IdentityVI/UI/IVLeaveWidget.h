#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "IVLeaveWidget.generated.h"

/** 对局中的"继续 / 离开"菜单。联机对局不会暂停。 */
UCLASS()
class UIVLeaveWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeOnInitialized() override;
	void Open();
	void Close();
};
