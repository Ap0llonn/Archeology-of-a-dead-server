#include "MonitoringApplication.h"

#include "OperatingSystemComponent.h"

void UMonitoringApplication::Initialize_Implementation()
{
	Bind(UMonitoringSubsystem::Get(GetOperatingSystem()));
}

void UMonitoringApplication::OnClosing_Implementation()
{
	Unbind();
}

void UMonitoringApplication::InitializeForTest(UMonitoringSubsystem* InMonitoring)
{
	Bind(InMonitoring);
}

void UMonitoringApplication::Bind(UMonitoringSubsystem* InMonitoring)
{
	Unbind();
	Monitoring = InMonitoring;
	if (Monitoring)
	{
		ServersHandle = Monitoring->OnServersChangedNative.AddUObject(this, &ThisClass::HandleServersChanged);
		SampledHandle = Monitoring->OnSampledNative.AddUObject(this, &ThisClass::HandleSampled);
		AlertHandle = Monitoring->OnAlertNative.AddUObject(this, &ThisClass::HandleAlert);
		Monitoring->AcknowledgeAlerts();
	}
}

void UMonitoringApplication::Unbind()
{
	if (Monitoring)
	{
		Monitoring->OnServersChangedNative.Remove(ServersHandle);
		Monitoring->OnSampledNative.Remove(SampledHandle);
		Monitoring->OnAlertNative.Remove(AlertHandle);
	}
	ServersHandle.Reset();
	SampledHandle.Reset();
	AlertHandle.Reset();
}

TArray<FServerSnapshot> UMonitoringApplication::GetServers() const
{
	return Monitoring ? Monitoring->GetServers() : TArray<FServerSnapshot>();
}

TArray<float> UMonitoringApplication::GetHistory(FName ServerId, EServerMetric Metric) const
{
	return Monitoring ? Monitoring->GetHistory(ServerId, Metric) : TArray<float>();
}

FMonitoringGlobalSnapshot UMonitoringApplication::GetGlobal() const
{
	return Monitoring ? Monitoring->GetGlobal() : FMonitoringGlobalSnapshot();
}

TArray<float> UMonitoringApplication::GetGlobalHistory(EServerMetric Metric) const
{
	return Monitoring ? Monitoring->GetGlobalHistory(Metric) : TArray<float>();
}

TArray<FMonitoringAlert> UMonitoringApplication::GetAlerts() const
{
	return Monitoring ? Monitoring->GetAlerts() : TArray<FMonitoringAlert>();
}

bool UMonitoringApplication::IsAlarmActive() const
{
	for (const FServerSnapshot& Server : GetServers())
	{
		if (Server.Status == EServerStatus::Down || Server.Status == EServerStatus::Unreachable)
		{
			return true;
		}
	}
	return false;
}

void UMonitoringApplication::HandleServersChanged()
{
	OnServersChangedNative.Broadcast();
	OnServersChanged.Broadcast();
}

void UMonitoringApplication::HandleSampled()
{
	OnSampledNative.Broadcast();
	OnSampled.Broadcast();
}

void UMonitoringApplication::HandleAlert(const FMonitoringAlert& Alert)
{
	// The window is open, so the player sees the alert: it never counts toward the badge.
	if (Monitoring)
	{
		Monitoring->AcknowledgeAlerts();
	}
	OnAlertNative.Broadcast(Alert);
	OnAlert.Broadcast(Alert);
}
