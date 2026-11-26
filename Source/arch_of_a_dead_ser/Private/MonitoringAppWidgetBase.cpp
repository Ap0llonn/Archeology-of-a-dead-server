#include "MonitoringAppWidgetBase.h"

#include "Components/Widget.h"
#include "Kismet/GameplayStatics.h"
#include "MonitoringApplication.h"

void UMonitoringAppWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	AlarmTime = 0.f;
	bAlarmShowing = false;
	SetOverlayLit(false);
}

void UMonitoringAppWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const UMonitoringApplication* Monitoring = Cast<UMonitoringApplication>(Application);
	const bool bAlarm = Monitoring && Monitoring->IsAlarmActive();
	if (!bAlarm)
	{
		if (bAlarmShowing)
		{
			bAlarmShowing = false;
			SetOverlayLit(false);
		}
		return;
	}

	const float Period = FMath::Max(FlashPeriodSeconds, 0.1f);
	const bool bNewCycle = !bAlarmShowing || FMath::FloorToInt(AlarmTime / Period) != FMath::FloorToInt((AlarmTime + InDeltaTime) / Period);
	if (bAlarmShowing)
	{
		AlarmTime += InDeltaTime;
	}
	else
	{
		bAlarmShowing = true;
		AlarmTime = 0.f;
	}

	if (bNewCycle && AlarmSound)
	{
		UGameplayStatics::PlaySound2D(this, AlarmSound);
	}
	SetOverlayLit(FMath::Fmod(AlarmTime, Period) < Period * FlashOnFraction);
}

void UMonitoringAppWidgetBase::SetOverlayLit(bool bLit)
{
	if (AlarmOverlay)
	{
		AlarmOverlay->SetVisibility(bLit ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}
