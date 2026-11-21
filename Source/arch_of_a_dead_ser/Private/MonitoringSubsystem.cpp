#include "MonitoringSubsystem.h"

#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "InvestigationStateSubsystem.h"
#include "MonitoringStates.h"

namespace
{
	constexpr EServerMetric AllMetrics[] = {
		EServerMetric::Uptime, EServerMetric::ErrorRate, EServerMetric::ResponseTime, EServerMetric::Health};

	/** Clock slack so 10 steps of 0.1 s count as a whole second. */
	constexpr double SampleSlack = 1e-4;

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
	return bInitialized && !bTestMode;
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
	if (State)
	{
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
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
	}
	TagAddedHandle.Reset();
}

void UMonitoringSubsystem::HandleTagAdded(FGameplayTag Tag)
{
	if (LoadedTable && Resolve(/*bSettle*/ false))
	{
		OnServersChangedNative.Broadcast();
		OnServersChanged.Broadcast();
	}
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
	if (!Server.IsUnreachable())
	{
		// An unreachable server keeps its base frozen at the last real values.
		FMemory::Memcpy(Server.Base, Server.From, sizeof(Server.Base));
	}
	UpdateBase(Server);
	UpdateCurrent(Server);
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
	for (FServer& Server : Servers)
	{
		Server.Elapsed += DeltaSeconds;
		UpdateBase(Server);
		UpdateCurrent(Server);
	}

	SinceSample += DeltaSeconds;
	while (SinceSample >= 1.0 - SampleSlack)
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
		Server.Noise[Index] = Percent > 0.f
			? Server.Row.GetTarget(Metric) * Server.Random.FRandRange(-Percent, Percent) / 100.f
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

FServerSnapshot UMonitoringSubsystem::MakeSnapshot(const FServer& Server) const
{
	FServerSnapshot Snapshot;
	Snapshot.ServerId = Server.ServerId;
	Snapshot.DisplayName = Server.Row.DisplayName;
	Snapshot.TargetStatus = Server.Row.Status;
	Snapshot.Status = Snapshot.TargetStatus;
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
