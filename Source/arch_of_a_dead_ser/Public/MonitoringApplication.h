#pragma once

#include "CoreMinimal.h"
#include "MonitoringSubsystem.h"
#include "UApplicationBase.h"
#include "MonitoringApplication.generated.h"

/** Monitoring dashboard logic: forwards the always-on subsystem and acknowledges alerts while open. */
UCLASS(Blueprintable)
class ARCH_OF_A_DEAD_SER_API UMonitoringApplication : public UApplicationBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<FServerSnapshot> GetServers() const;

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<float> GetHistory(FName ServerId, EServerMetric Metric) const;

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	FMonitoringGlobalSnapshot GetGlobal() const;

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<float> GetGlobalHistory(EServerMetric Metric) const;

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<FMonitoringAlert> GetAlerts() const;

	/** True while any server shows Down or Unreachable: the dashboard flashes red and beeps. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	bool IsAlarmActive() const;

	UPROPERTY(BlueprintAssignable, Category = "Monitoring")
	FMonitoringEvent OnServersChanged;

	UPROPERTY(BlueprintAssignable, Category = "Monitoring")
	FMonitoringEvent OnSampled;

	UPROPERTY(BlueprintAssignable, Category = "Monitoring")
	FMonitoringAlertEvent OnAlert;

	FMonitoringEventNative OnServersChangedNative;
	FMonitoringEventNative OnSampledNative;
	FMonitoringAlertEventNative OnAlertNative;

	/** Test seam: run without an OS or world. */
	void InitializeForTest(UMonitoringSubsystem* InMonitoring);

protected:
	virtual void Initialize_Implementation() override;
	virtual void OnClosing_Implementation() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UMonitoringSubsystem> Monitoring;

	FDelegateHandle ServersHandle;
	FDelegateHandle SampledHandle;
	FDelegateHandle AlertHandle;

	void Bind(UMonitoringSubsystem* InMonitoring);
	void Unbind();
	void HandleServersChanged();
	void HandleSampled();
	void HandleAlert(const FMonitoringAlert& Alert);
};
