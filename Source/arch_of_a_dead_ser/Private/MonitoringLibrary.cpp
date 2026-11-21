#include "MonitoringLibrary.h"

namespace
{
	const FLinearColor HealthyColor(0.24f, 0.81f, 0.56f, 1.f);
	const FLinearColor DegradedColor(0.94f, 0.71f, 0.24f, 1.f);
	const FLinearColor WarnColor(0.85f, 0.30f, 0.20f, 1.f);
	const FLinearColor MutedColor(0.42f, 0.50f, 0.56f, 1.f);
}

FText UMonitoringLibrary::FormatMetric(const FServerSnapshot& Server, EServerMetric Metric)
{
	if (!Server.bHasData)
	{
		switch (Metric)
		{
		case EServerMetric::Uptime:
		case EServerMetric::ErrorRate: return FText::FromString(TEXT("no data"));
		case EServerMetric::ResponseTime: return FText::FromString(TEXT("timeout"));
		case EServerMetric::Health: return FText::FromString(TEXT("?"));
		}
		return FText::GetEmpty();
	}

	switch (Metric)
	{
	case EServerMetric::Uptime: return FText::FromString(FString::Printf(TEXT("%.2f%%"), Server.Uptime));
	case EServerMetric::ErrorRate: return FText::FromString(FString::Printf(TEXT("%.1f%%"), Server.ErrorRate));
	case EServerMetric::ResponseTime:
		return Server.bResponseTimeout
			? FText::FromString(TEXT("timeout"))
			: FText::FromString(FString::Printf(TEXT("%d ms"), FMath::RoundToInt(Server.ResponseTimeMs)));
	case EServerMetric::Health: return FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(Server.Health)));
	}
	return FText::GetEmpty();
}

FText UMonitoringLibrary::StatusLabel(EServerStatus Status)
{
	switch (Status)
	{
	case EServerStatus::Healthy: return FText::FromString(TEXT("Healthy"));
	case EServerStatus::Degraded: return FText::FromString(TEXT("Degraded"));
	case EServerStatus::Down: return FText::FromString(TEXT("Down"));
	case EServerStatus::Unreachable: return FText::FromString(TEXT("Unreachable"));
	}
	return FText::GetEmpty();
}

FLinearColor UMonitoringLibrary::StatusColor(EServerStatus Status)
{
	switch (Status)
	{
	case EServerStatus::Healthy: return HealthyColor;
	case EServerStatus::Degraded: return DegradedColor;
	case EServerStatus::Down: return WarnColor;
	case EServerStatus::Unreachable: return MutedColor;
	}
	return MutedColor;
}

FLinearColor UMonitoringLibrary::SeverityColor(EMonitoringAlertSeverity Severity)
{
	switch (Severity)
	{
	case EMonitoringAlertSeverity::Info: return MutedColor;
	case EMonitoringAlertSeverity::Warning: return DegradedColor;
	case EMonitoringAlertSeverity::Critical: return WarnColor;
	}
	return MutedColor;
}
