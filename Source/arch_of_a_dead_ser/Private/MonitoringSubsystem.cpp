#include "MonitoringSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InvestigationStateSubsystem.h"
#include "MonitoringStates.h"

DEFINE_LOG_CATEGORY_STATIC(LogMonitoring, Log, All);

namespace
{
	constexpr EServerMetric AllMetrics[] = {
		EServerMetric::Uptime, EServerMetric::ErrorRate, EServerMetric::ResponseTime, EServerMetric::Health};

	/** Clock slack so 10 steps of 0.1 s count as a whole second, and an event due at t fires on the step reaching t. */
	constexpr double ClockSlack = 1e-4;

	/** The in-world clock reads 14:00 when the simulation starts. */
	constexpr int64 ClockStartSeconds = 14 * 3600;

	FText MakeClockText(double SimTime)
	{
		const int64 Seconds = ClockStartSeconds + FMath::FloorToInt64(FMath::Max(SimTime, 0.0));
		const int64 Hours = (Seconds / 3600) % 24;
		const int64 Minutes = (Seconds / 60) % 60;
		return FText::FromString(FString::Printf(TEXT("%02lld:%02lld"), Hours, Minutes));
	}

	FString StatusName(EServerStatus Status)
	{
		return StaticEnum<EServerStatus>()->GetNameStringByValue(static_cast<int64>(Status));
	}

	float SmoothStep(float Alpha) { return Alpha * Alpha * (3.f - 2.f * Alpha); }

	float ClampMetric(EServerMetric Metric, float Value)
	{
		return Metric == EServerMetric::ResponseTime ? FMath::Max(Value, 0.f) : FMath::Clamp(Value, 0.f, 100.f);
	}
}

UMonitoringSubsystem::UMonitoringSubsystem()
	: FTickableGameObject(ETickableTickType::Never)
	, ServerStatesTable(FSoftObjectPath(TEXT("/Game/Features/Computers/DT_ServerStates.DT_ServerStates")))
{
}

UMonitoringSubsystem* UMonitoringSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMonitoringSubsystem>() : nullptr;
}

void UMonitoringSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UInvestigationStateSubsystem* InvestigationState = Collection.InitializeDependency<UInvestigationStateSubsystem>();
	Bind(ServerStatesTable.LoadSynchronous(), InvestigationState);
	SetTickableTickType(ETickableTickType::Conditional);
}

void UMonitoringSubsystem::Deinitialize()
{
	SetTickableTickType(ETickableTickType::Never);
	Unbind();
	bInitialized = false;
	Super::Deinitialize();
}

void UMonitoringSubsystem::InitializeForTest(UDataTable* Table, UInvestigationStateSubsystem* InState)
{
	bTestMode = true;
	Bind(Table, InState);
}

void UMonitoringSubsystem::AdvanceForTest(float Seconds)
{
	const int32 Steps = FMath::CeilToInt(Seconds / StepSeconds - 1e-3f);
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		Step(Seconds / Steps);
	}
}

void UMonitoringSubsystem::Tick(float DeltaTime)
{
	Step(DeltaTime);
}

bool UMonitoringSubsystem::IsTickable() const
{
	// Without a world (editor, PIE startup or travel) the subsystem must not be ticked by every world.
	return bInitialized && !bTestMode && GetTickableGameObjectWorld() != nullptr;
}

UWorld* UMonitoringSubsystem::GetTickableGameObjectWorld() const
{
	// Ticking with the game world makes the simulation pause with the game.
	const UGameInstance* GameInstance = bTestMode ? nullptr : GetGameInstance();
	return GameInstance ? GameInstance->GetWorld() : nullptr;
}

TStatId UMonitoringSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMonitoringSubsystem, STATGROUP_Tickables);
}

void UMonitoringSubsystem::Bind(UDataTable* Table, UInvestigationStateSubsystem* InState)
{
	Unbind();
	LoadedTable = Table;
	State = InState;
	Servers.Reset();
	SinceSample = 0.0;
	SimTime = 0.0;
	PendingEvents.Reset();
	Alerts.Reset();
	UnacknowledgedAlertCount = 0;
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
		ResetHandle = State->OnResetNative.AddUObject(this, &ThisClass::HandleReset);
	}
	// Warns once when the table is missing; later tags skip resolving.
	Resolve(/*bSettle*/ true);
	bInitialized = true;
}

void UMonitoringSubsystem::Unbind()
{
	if (State && TagAddedHandle.IsValid())
	{
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnResetNative.Remove(ResetHandle);
	}
	TagAddedHandle.Reset();
	ResetHandle.Reset();
}

void UMonitoringSubsystem::HandleReset()
{
	Bind(LoadedTable, State);
	BroadcastServersChanged();
	OnAlertCountChangedNative.Broadcast();
	OnAlertCountChanged.Broadcast();
}

void UMonitoringSubsystem::HandleTagAdded(FGameplayTag Tag)
{
	if (!LoadedTable)
	{
		return;
	}
	const bool bResolved = Resolve(/*bSettle*/ false);
	// Events due at once (no delay, instant transition) switch the status before anyone sees the change.
	if (FireDueEvents() || bResolved)
	{
		BroadcastServersChanged();
	}
}

void UMonitoringSubsystem::BroadcastServersChanged()
{
	OnServersChangedNative.Broadcast();
	OnServersChanged.Broadcast();
}

bool UMonitoringSubsystem::Resolve(bool bSettle)
{
	const TArray<FServerStateSelection> Selections = MonitoringStates::ResolveActiveStates(LoadedTable,
		State ? State->GetTags() : FGameplayTagContainer());

	bool bChanged = Selections.Num() != Servers.Num();
	TArray<FServer> Resolved;
	Resolved.Reserve(Selections.Num());
	for (const FServerStateSelection& Selection : Selections)
	{
		const int32 Existing = Servers.IndexOfByPredicate([&Selection](const FServer& Server)
		{
			return Server.ServerId == Selection.ServerId;
		});
		if (Existing != INDEX_NONE)
		{
			FServer& Server = Resolved.Add_GetRef(MoveTemp(Servers[Existing]));
			if (Server.RowName != Selection.RowName)
			{
				EnterState(Server, Selection, /*bNewServer*/ false);
				bChanged = true;
			}
			continue;
		}

		FServer& Server = Resolved.AddDefaulted_GetRef();
		Server.ServerId = Selection.ServerId;
		Server.Random.Initialize(static_cast<int32>(GetTypeHash(Selection.ServerId)));
		if (bSettle)
		{
			Server.RowName = Selection.RowName;
			Server.Row = Selection.Row;
			Server.DisplayedStatus = Server.Row.Status;
			Settle(Server);
		}
		else
		{
			EnterState(Server, Selection, /*bNewServer*/ true);
		}
		bChanged = true;
	}
	Servers = MoveTemp(Resolved);
	return bChanged;
}

void UMonitoringSubsystem::EnterState(FServer& Server, const FServerStateSelection& Selection, bool bNewServer)
{
	const bool bHadData = !bNewServer && Server.HasData();
	const bool bWasUnreachable = !bNewServer && Server.IsUnreachable();
	if (bHadData)
	{
		FMemory::Memcpy(Server.LastReal, Server.Base, sizeof(Server.Base));
		Server.bHasLastReal = true;
	}

	if (bNewServer || (bWasUnreachable && !Server.bHasLastReal))
	{
		FMemory::Memzero(Server.From, sizeof(Server.From));
		Server.bFromNoData = true;
	}
	else if (bWasUnreachable)
	{
		FMemory::Memcpy(Server.From, Server.LastReal, sizeof(Server.From));
		Server.bFromNoData = false;
	}
	else
	{
		FMemory::Memcpy(Server.From, Server.Base, sizeof(Server.From));
		Server.bFromNoData = !bHadData;
	}

	Server.RowName = Selection.RowName;
	Server.Row = Selection.Row;
	Server.Elapsed = 0.f;
	if (bNewServer)
	{
		// Shows as unreachable until its event switches it to the row's status.
		Server.DisplayedStatus = EServerStatus::Unreachable;
	}
	if (!Server.IsUnreachable())
	{
		// An unreachable server keeps its base frozen at the last real values.
		FMemory::Memcpy(Server.Base, Server.From, sizeof(Server.Base));
	}
	UpdateBase(Server);
	// The previous row's noise amplitude must not linger until the next sample.
	RedrawNoise(Server);
	UpdateCurrent(Server);
	EnqueueEvent(Server);
}

void UMonitoringSubsystem::EnqueueEvent(const FServer& Server)
{
	FPendingEvent Event;
	Event.ServerId = Server.ServerId;
	Event.Status = Server.Row.Status;
	Event.bHasAlert = !Server.Row.AlertText.IsEmpty();
	if (Event.bHasAlert)
	{
		Event.AlertText = Server.Row.AlertText;
		Event.AlertSeverity = Server.Row.AlertSeverity;
		Event.FireTime = SimTime + FMath::Max(Server.Row.AlertDelaySeconds, 0.f);
	}
	else
	{
		Event.FireTime = SimTime + FMath::Max(Server.Row.TransitionSeconds, 0.f) * 0.5;
	}

	// A newer state's switch never overtakes a pending one of the same server.
	for (const FPendingEvent& Pending : PendingEvents)
	{
		if (Pending.ServerId == Event.ServerId)
		{
			Event.FireTime = FMath::Max(Event.FireTime, Pending.FireTime);
		}
	}

	// After every event due no later than this one, so ties keep enqueue order.
	const int32 Index = PendingEvents.IndexOfByPredicate([&Event](const FPendingEvent& Pending)
	{
		return Pending.FireTime > Event.FireTime;
	});
	PendingEvents.Insert(MoveTemp(Event), Index == INDEX_NONE ? PendingEvents.Num() : Index);
}

bool UMonitoringSubsystem::FireDueEvents()
{
	bool bStatusChanged = false;
	// Pop before handling: alert listeners may add tags, which enqueue new events.
	while (PendingEvents.Num() > 0 && PendingEvents[0].FireTime <= SimTime + ClockSlack)
	{
		const FPendingEvent Event = MoveTemp(PendingEvents[0]);
		PendingEvents.RemoveAt(0);
		if (FServer* Server = FindServer(Event.ServerId))
		{
			bStatusChanged |= Server->DisplayedStatus != Event.Status;
			Server->DisplayedStatus = Event.Status;
		}
		if (Event.bHasAlert)
		{
			AddAlert(Event);
		}
	}
	return bStatusChanged;
}

void UMonitoringSubsystem::AddAlert(const FPendingEvent& Event)
{
	FMonitoringAlert Alert;
	Alert.ServerId = Event.ServerId;
	Alert.Text = Event.AlertText;
	Alert.Severity = Event.AlertSeverity;
	Alert.SimTime = static_cast<float>(SimTime);
	Alert.ClockText = MakeClockText(SimTime);

	Alerts.Insert(Alert, 0);
	if (Alerts.Num() > MaxAlerts)
	{
		Alerts.SetNum(MaxAlerts);
	}
	if (Alert.Severity != EMonitoringAlertSeverity::Info)
	{
		++UnacknowledgedAlertCount;
	}

	OnAlertNative.Broadcast(Alert);
	OnAlert.Broadcast(Alert);
	OnAlertCountChangedNative.Broadcast();
	OnAlertCountChanged.Broadcast();
}

void UMonitoringSubsystem::Settle(FServer& Server)
{
	Server.Elapsed = Server.Row.TransitionSeconds;
	Server.bFromNoData = false;
	for (const EServerMetric Metric : AllMetrics)
	{
		const int32 Index = static_cast<int32>(Metric);
		Server.Base[Index] = Server.From[Index] = Server.IsUnreachable() ? 0.f : Server.Row.GetTarget(Metric);
	}
	UpdateBase(Server);
	for (int32 Sample = 0; Sample < HistorySize; ++Sample)
	{
		RedrawNoise(Server);
		UpdateCurrent(Server);
		AppendSample(Server);
	}
}

void UMonitoringSubsystem::Step(float DeltaSeconds)
{
	SimTime += DeltaSeconds;
	for (FServer& Server : Servers)
	{
		Server.Elapsed += DeltaSeconds;
		UpdateBase(Server);
		UpdateCurrent(Server);
	}
	if (FireDueEvents())
	{
		BroadcastServersChanged();
	}

	SinceSample += DeltaSeconds;
	while (SinceSample >= 1.0 - ClockSlack)
	{
		SinceSample = FMath::Max(SinceSample - 1.0, 0.0);
		for (FServer& Server : Servers)
		{
			RedrawNoise(Server);
			UpdateCurrent(Server);
			AppendSample(Server);
		}
		OnSampledNative.Broadcast();
		OnSampled.Broadcast();
	}
}

void UMonitoringSubsystem::UpdateBase(FServer& Server) const
{
	if (Server.IsUnreachable())
	{
		return;
	}
	const float Alpha = Server.Alpha();
	const float Eased = SmoothStep(Alpha);
	for (const EServerMetric Metric : AllMetrics)
	{
		const int32 Index = static_cast<int32>(Metric);
		const float Target = Server.Row.GetTarget(Metric);
		Server.Base[Index] = Alpha >= 1.f ? Target : FMath::Lerp(Server.From[Index], Target, Eased);
	}
	if (Server.HasData())
	{
		FMemory::Memcpy(Server.LastReal, Server.Base, sizeof(Server.LastReal));
		Server.bHasLastReal = true;
	}
}

void UMonitoringSubsystem::UpdateCurrent(FServer& Server) const
{
	const bool bNoise = !Server.IsUnreachable();
	for (const EServerMetric Metric : AllMetrics)
	{
		const int32 Index = static_cast<int32>(Metric);
		Server.Current[Index] = ClampMetric(Metric, Server.Base[Index] + (bNoise ? Server.Noise[Index] : 0.f));
	}
}

void UMonitoringSubsystem::RedrawNoise(FServer& Server) const
{
	const float Percent = FMath::Max(Server.Row.NoisePercent, 0.f);
	for (const EServerMetric Metric : AllMetrics)
	{
		const int32 Index = static_cast<int32>(Metric);
		const float Target = Server.Row.GetTarget(Metric);
		// Uptime noise scales with the headroom below 100 so a 99.98% target stays near 100.
		const float Scale = Metric == EServerMetric::Uptime ? FMath::Max(100.f - Target, 0.f) : Target;
		Server.Noise[Index] = Percent > 0.f
			? Scale * Server.Random.FRandRange(-Percent, Percent) / 100.f
			: 0.f;
	}
}

void UMonitoringSubsystem::AppendSample(FServer& Server) const
{
	const bool bHasData = Server.HasData();
	for (int32 Index = 0; Index < MetricCount; ++Index)
	{
		TArray<float>& History = Server.History[Index];
		if (History.Num() >= HistorySize)
		{
			History.RemoveAt(0, History.Num() - HistorySize + 1, EAllowShrinking::No);
		}
		History.Add(bHasData ? Server.Current[Index] : std::numeric_limits<float>::quiet_NaN());
	}
}

float UMonitoringSubsystem::FServer::Alpha() const
{
	if (IsUnreachable() || Row.TransitionSeconds <= 0.f)
	{
		return 1.f;
	}
	return FMath::Clamp(Elapsed / Row.TransitionSeconds, 0.f, 1.f);
}

bool UMonitoringSubsystem::FServer::HasData() const
{
	return !IsUnreachable() && (!bFromNoData || Alpha() > 0.5f);
}

const UMonitoringSubsystem::FServer* UMonitoringSubsystem::FindServer(FName ServerId) const
{
	return Servers.FindByPredicate([ServerId](const FServer& Server) { return Server.ServerId == ServerId; });
}

UMonitoringSubsystem::FServer* UMonitoringSubsystem::FindServer(FName ServerId)
{
	return Servers.FindByPredicate([ServerId](const FServer& Server) { return Server.ServerId == ServerId; });
}

FServerSnapshot UMonitoringSubsystem::MakeSnapshot(const FServer& Server) const
{
	FServerSnapshot Snapshot;
	Snapshot.ServerId = Server.ServerId;
	Snapshot.DisplayName = Server.Row.DisplayName;
	Snapshot.TargetStatus = Server.Row.Status;
	Snapshot.Status = Server.DisplayedStatus;
	Snapshot.Uptime = Server.Current[static_cast<int32>(EServerMetric::Uptime)];
	Snapshot.ErrorRate = Server.Current[static_cast<int32>(EServerMetric::ErrorRate)];
	Snapshot.ResponseTimeMs = Server.Current[static_cast<int32>(EServerMetric::ResponseTime)];
	Snapshot.Health = Server.Current[static_cast<int32>(EServerMetric::Health)];
	Snapshot.bHasData = Server.HasData();
	Snapshot.bResponseTimeout = Server.Row.bResponseTimeout && Server.IsTransitionFinished();
	return Snapshot;
}

TArray<FServerSnapshot> UMonitoringSubsystem::GetServers() const
{
	TArray<FServerSnapshot> Result;
	Result.Reserve(Servers.Num());
	for (const FServer& Server : Servers)
	{
		Result.Add(MakeSnapshot(Server));
	}
	return Result;
}

TArray<float> UMonitoringSubsystem::GetHistory(FName ServerId, EServerMetric Metric) const
{
	const FServer* Server = FindServer(ServerId);
	const int32 Index = static_cast<int32>(Metric);
	return Server && Index >= 0 && Index < MetricCount ? Server->History[Index] : TArray<float>();
}

FMonitoringGlobalSnapshot UMonitoringSubsystem::GetGlobal() const
{
	FMonitoringGlobalSnapshot Result;
	Result.ServerCount = Servers.Num();
	int32 WithData = 0;
	for (const FServer& Server : Servers)
	{
		const FServerSnapshot Snapshot = MakeSnapshot(Server);
		switch (Snapshot.bHasData ? Snapshot.Status : EServerStatus::Unreachable)
		{
		case EServerStatus::Healthy: ++Result.HealthyCount; break;
		case EServerStatus::Degraded: ++Result.DegradedCount; break;
		case EServerStatus::Down: ++Result.DownCount; break;
		case EServerStatus::Unreachable: ++Result.UnreachableCount; break;
		}
		if (Snapshot.bHasData)
		{
			++WithData;
			Result.Uptime += Snapshot.Uptime;
			Result.ErrorRate += Snapshot.ErrorRate;
			Result.ResponseTimeMs += Snapshot.ResponseTimeMs;
			Result.Health += Snapshot.Health;
		}
	}
	Result.bHasData = WithData > 0;
	if (WithData > 0)
	{
		Result.Uptime /= WithData;
		Result.ErrorRate /= WithData;
		Result.ResponseTimeMs /= WithData;
		Result.Health /= WithData;
	}
	return Result;
}

TArray<float> UMonitoringSubsystem::GetGlobalHistory(EServerMetric Metric) const
{
	const int32 Index = static_cast<int32>(Metric);
	TArray<float> Result;
	if (Index < 0 || Index >= MetricCount)
	{
		return Result;
	}
	int32 Longest = 0;
	for (const FServer& Server : Servers)
	{
		Longest = FMath::Max(Longest, Server.History[Index].Num());
	}
	Result.Reserve(Longest);
	for (int32 I = 0; I < Longest; ++I)
	{
		const int32 Offset = Longest - 1 - I;
		double Sum = 0.0;
		int32 Count = 0;
		for (const FServer& Server : Servers)
		{
			const TArray<float>& History = Server.History[Index];
			if (History.Num() > Offset)
			{
				const float Value = History[History.Num() - 1 - Offset];
				if (!FMath::IsNaN(Value))
				{
					Sum += Value;
					++Count;
				}
			}
		}
		Result.Add(Count > 0 ? static_cast<float>(Sum / Count) : std::numeric_limits<float>::quiet_NaN());
	}
	return Result;
}

TArray<FMonitoringAlert> UMonitoringSubsystem::GetAlerts() const
{
	return Alerts;
}

int32 UMonitoringSubsystem::GetUnacknowledgedAlertCount() const
{
	return UnacknowledgedAlertCount;
}

void UMonitoringSubsystem::AcknowledgeAlerts()
{
	UnacknowledgedAlertCount = 0;
	OnAlertCountChangedNative.Broadcast();
	OnAlertCountChanged.Broadcast();
}

void UMonitoringSubsystem::DumpToLog() const
{
	UE_LOG(LogMonitoring, Display, TEXT("Monitoring: %d servers, sim time %.1f s, %d pending events, %d alerts (%d unacknowledged)."),
		Servers.Num(), SimTime, PendingEvents.Num(), Alerts.Num(), UnacknowledgedAlertCount);
	const FMonitoringGlobalSnapshot Global = GetGlobal();
	UE_LOG(LogMonitoring, Display,
		TEXT("  global: servers=%d healthy=%d degraded=%d down=%d unreachable=%d uptime=%.2f error=%.2f response=%.1fms health=%.1f hasData=%d"),
		Global.ServerCount, Global.HealthyCount, Global.DegradedCount, Global.DownCount, Global.UnreachableCount,
		Global.Uptime, Global.ErrorRate, Global.ResponseTimeMs, Global.Health, Global.bHasData ? 1 : 0);
	for (const FServer& Server : Servers)
	{
		const FServerSnapshot Snapshot = MakeSnapshot(Server);
		UE_LOG(LogMonitoring, Display,
			TEXT("  %s [%s] displayed=%s target=%s uptime=%.2f error=%.2f response=%.1fms health=%.1f hasData=%d"),
			*Snapshot.ServerId.ToString(), *Server.RowName.ToString(), *StatusName(Snapshot.Status),
			*StatusName(Snapshot.TargetStatus), Snapshot.Uptime, Snapshot.ErrorRate, Snapshot.ResponseTimeMs,
			Snapshot.Health, Snapshot.bHasData ? 1 : 0);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GMonitoringDumpCommand(
	TEXT("Monitoring.Dump"),
	TEXT("Log every monitored server's displayed and target status and current values."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const UMonitoringSubsystem* Monitoring = UMonitoringSubsystem::Get(World);
		if (!Monitoring)
		{
			UE_LOG(LogMonitoring, Warning, TEXT("Monitoring.Dump: no game instance."));
			return;
		}
		Monitoring->DumpToLog();
	}));
