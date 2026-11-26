#pragma once

#include "CoreMinimal.h"
#include "ApplicationWidgetBase.h"
#include "MonitoringAppWidgetBase.generated.h"

class USoundBase;

/**
 * Base for WBP_MonitoringApp. While the bound UMonitoringApplication reports an alarm (a server Down or
 * Unreachable), flashes the AlarmOverlay widget red and plays AlarmSound at the start of every flash.
 */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UMonitoringAppWidgetBase : public UApplicationWidgetBase
{
	GENERATED_BODY()

public:
	/** Played at the start of each flash while the alarm is on and the dashboard is open. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring|Alarm")
	TObjectPtr<USoundBase> AlarmSound;

	/** Seconds per flash (on then off); one beep per flash. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring|Alarm", meta = (ClampMin = "0.1"))
	float FlashPeriodSeconds = 1.f;

	/** Share of each period the overlay is lit. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring|Alarm", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float FlashOnFraction = 0.5f;

	UFUNCTION(BlueprintPure, Category = "Monitoring|Alarm")
	bool IsAlarmShowing() const { return bAlarmShowing; }

protected:
	/** Red, hit-test-invisible layer over the dashboard. Optional: the beep still plays without it. */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring|Alarm", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> AlarmOverlay;

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void SetOverlayLit(bool bLit);

	float AlarmTime = 0.f;
	bool bAlarmShowing = false;
};
