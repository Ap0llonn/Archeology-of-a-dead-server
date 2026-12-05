#include "OSClockWidget.h"

#include "Components/TextBlock.h"
#include "ShiftClockSubsystem.h"

void UOSClockWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	// Designer preview and worlds without a clock show the shift start time.
	if (ClockText)
	{
		ClockText->SetText(UShiftClockSubsystem::FormatMinuteOfDay(UShiftClockSubsystem::DefaultStartMinuteOfDay));
	}
}

void UOSClockWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
	{
		MinuteHandle = Clock->OnMinuteChangedNative.AddUObject(this, &UOSClockWidget::Refresh);
		Refresh(Clock->GetMinuteOfDay());
	}
}

void UOSClockWidget::NativeDestruct()
{
	if (UShiftClockSubsystem* Clock = UShiftClockSubsystem::Get(this))
	{
		Clock->OnMinuteChangedNative.Remove(MinuteHandle);
	}
	MinuteHandle.Reset();
	Super::NativeDestruct();
}

void UOSClockWidget::Refresh(int32 MinuteOfDay)
{
	if (ClockText)
	{
		ClockText->SetText(UShiftClockSubsystem::FormatMinuteOfDay(MinuteOfDay));
	}
	OnClockUpdated(MinuteOfDay);
}
