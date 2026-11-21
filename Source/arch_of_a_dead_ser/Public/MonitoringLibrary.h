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

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FText StatusLabel(EServerStatus Status);

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FLinearColor StatusColor(EServerStatus Status);

	UFUNCTION(BlueprintPure, Category = "Monitoring")
	static FLinearColor SeverityColor(EMonitoringAlertSeverity Severity);
};
