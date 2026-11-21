#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "MonitoringTypes.generated.h"

UENUM(BlueprintType)
enum class EServerStatus : uint8
{
	Healthy,
	Degraded,
	Down,
	Unreachable
};

UENUM(BlueprintType)
enum class EMonitoringAlertSeverity : uint8
{
	Info,
	Warning,
	Critical
};

UENUM(BlueprintType)
enum class EServerMetric : uint8
{
	Uptime,
	ErrorRate,
	ResponseTime,
	Health
};

/** One state of one monitored server. The row name is unique per state; ServerId groups states of the same server. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FServerStateRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	FName ServerId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	FText DisplayName;

	/** Position of the server's card on the dashboard (ascending). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	int32 CardOrder = 0;

	/** Incident that activates this state. Empty = the starting state. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring", meta = (Categories = "Incident"))
	FGameplayTag ActivationTag;

	/** Among a server's eligible states, the highest StateOrder is the active one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	int32 StateOrder = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	EServerStatus Status = EServerStatus::Healthy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float UptimePercent = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float ErrorRatePercent = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float ResponseTimeMs = 0.f;

	/** The response time is shown as a timeout instead of a number. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	bool bResponseTimeout = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float HealthScore = 100.f;

	/** Seconds the displayed values take to drift to this state's targets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float TransitionSeconds = 30.f;

	/** Live jitter around the targets, as a percentage of each value. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float NoisePercent = 3.f;

	/** Alert raised when this state activates. Empty = no alert. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	FText AlertText;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	EMonitoringAlertSeverity AlertSeverity = EMonitoringAlertSeverity::Warning;

	/** Seconds after activation before the alert appears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monitoring")
	float AlertDelaySeconds = 0.f;

	float GetTarget(EServerMetric Metric) const
	{
		switch (Metric)
		{
		case EServerMetric::Uptime: return UptimePercent;
		case EServerMetric::ErrorRate: return ErrorRatePercent;
		case EServerMetric::ResponseTime: return ResponseTimeMs;
		case EServerMetric::Health: return HealthScore;
		}
		return 0.f;
	}
};

/** The state chosen for one server by MonitoringStates::ResolveActiveStates. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FServerStateSelection
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FName ServerId;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FName RowName;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FServerStateRow Row;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	int32 CardOrder = 0;
};

/** One entry of the monitoring event log. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FMonitoringAlert
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FName ServerId;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FText Text;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	EMonitoringAlertSeverity Severity = EMonitoringAlertSeverity::Warning;

	/** Game seconds since the simulation started when the alert fired. */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	float SimTime = 0.f;

	/** In-world clock time, "HH:MM" (14:00 plus SimTime). */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FText ClockText;
};
