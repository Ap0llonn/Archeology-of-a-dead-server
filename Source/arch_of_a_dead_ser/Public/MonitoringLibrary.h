#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MonitoringSubsystem.h"
#include "MonitoringTypes.h"
#include "MonitoringLibrary.generated.h"

/** Display formatting and colors for the monitoring dashboard. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMonitoringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** "99.98%", "12.4%", "1840 ms", "41"; "no data" / "timeout" / "?" when there is nothing to show. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FText FormatMetric(const FServerSnapshot& Server, EServerMetric Metric);

	/** Company-wide metric, same text as FormatMetric; "no data" for every metric when there is no data. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FText FormatGlobalMetric(const FMonitoringGlobalSnapshot& Global, EServerMetric Metric);

	/** "28 healthy · 1 degraded · 1 unreachable": healthy always, other counts only when above zero. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FText FormatTally(const FMonitoringGlobalSnapshot& Global);

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FText StatusLabel(EServerStatus Status);

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FLinearColor StatusColor(EServerStatus Status);

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FLinearColor SeverityColor(EMonitoringAlertSeverity Severity);
};
