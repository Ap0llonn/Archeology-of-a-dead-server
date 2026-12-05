#pragma once

#include "Blueprint/UserWidget.h"
#include "OSClockWidget.generated.h"

class UTextBlock;

/**
 * The OS screen's clock. Make a Widget Blueprint from this class with a TextBlock named
 * ClockText, then place it in WBP_OSRoot's taskbar. It shows the shift clock as "HH:MM".
 */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UOSClockWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ClockText;

	/** Called after the text updates, e.g. to tint the clock near the deadline. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Operating System|Clock")
	void OnClockUpdated(int32 MinuteOfDay);

	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	FDelegateHandle MinuteHandle;
	void Refresh(int32 MinuteOfDay);
};
