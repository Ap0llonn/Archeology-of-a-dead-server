#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MonitoringTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "MonitoringSubsystem.generated.h"

class UDataTable;
class UInvestigationStateSubsystem;

/** What the dashboard shows for one server right now. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FServerSnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FName ServerId;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	FText DisplayName;

	/** The status the card shows. */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	EServerStatus Status = EServerStatus::Healthy;

	/** The active row's status. */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	EServerStatus TargetStatus = EServerStatus::Healthy;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	float Uptime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	float ErrorRate = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	float ResponseTimeMs = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	float Health = 0.f;

	/** False while Unreachable or still coming online: show "no data". */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	bool bHasData = false;

	/** Show "timeout" for the response time. */
	UPROPERTY(BlueprintReadOnly, Category = "Monitoring")
	bool bResponseTimeout = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMonitoringEvent);
DECLARE_MULTICAST_DELEGATE(FMonitoringEventNative);

/**
 * Always-on simulation of the monitored servers: picks each server's state from the reached investigation tags,
 * eases values toward the state's targets, adds noise and samples a 10-minute history once per game second.
 */
UCLASS(Config = Game)
class ARCH_OF_A_DEAD_SER_API UMonitoringSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	UMonitoringSubsystem();

	static UMonitoringSubsystem* Get(const UObject* WorldContextObject);

	/** In card order. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<FServerSnapshot> GetServers() const;

	/** Oldest first, at most HistorySize samples. NaN = no data at that time. */
	UFUNCTION(BlueprintPure, Category = "Monitoring")
	TArray<float> GetHistory(FName ServerId, EServerMetric Metric) const;

	UPROPERTY(Config, EditAnywhere, Category = "Monitoring")
	TSoftObjectPtr<UDataTable> ServerStatesTable;

	/** A server's state or visibility changed. */
	UPROPERTY(BlueprintAssignable, Category = "Monitoring")
	FMonitoringEvent OnServersChanged;

	/** A sample was taken (once per game second): redraw values and graphs. */
	UPROPERTY(BlueprintAssignable, Category = "Monitoring")
	FMonitoringEvent OnSampled;

	/** Native mirrors of the events above, for C++ listeners. */
	FMonitoringEventNative OnServersChangedNative;
	FMonitoringEventNative OnSampledNative;

	/** Test seam: run without a game instance; disables ticking. */
	void InitializeForTest(UDataTable* Table, UInvestigationStateSubsystem* InState);

	/** Test seam: steps the simulation in StepSeconds increments. */
	void AdvanceForTest(float Seconds);

	static constexpr int32 HistorySize = 600;
	static constexpr float StepSeconds = 0.1f;
	static constexpr int32 MetricCount = 4;

	// USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual UWorld* GetTickableGameObjectWorld() const override;
	virtual TStatId GetStatId() const override;

private:
	/** Simulation state of one server; indexed by EServerMetric. */
	struct FServer
	{
		FName ServerId;
		FName RowName;
		FServerStateRow Row;
		FRandomStream Random;

		/** Eased value without noise, and the values the current transition started from. */
		float Base[MetricCount] = {};
		float From[MetricCount] = {};
		/** Base values the last time the server had data; the start point when leaving Unreachable. */
		float LastReal[MetricCount] = {};
		bool bHasLastReal = false;
		/** The current transition starts from no data: values show only past its halfway point. */
		bool bFromNoData = false;
		float Noise[MetricCount] = {};
		float Current[MetricCount] = {};
		float Elapsed = 0.f;

		TArray<float> History[MetricCount];

		float Alpha() const;
		bool IsUnreachable() const { return Row.Status == EServerStatus::Unreachable; }
		bool HasData() const;
		bool IsTransitionFinished() const { return Alpha() >= 1.f; }
	};

	void Bind(UDataTable* Table, UInvestigationStateSubsystem* InState);
	void Unbind();
	void HandleTagAdded(FGameplayTag Tag);

	/** Re-resolves the active states and starts transitions; true when any server changed. */
	bool Resolve(bool bSettle);
	void EnterState(FServer& Server, const FServerStateSelection& Selection, bool bNewServer);
	void Settle(FServer& Server);

	void Step(float DeltaSeconds);
	void UpdateBase(FServer& Server) const;
	void UpdateCurrent(FServer& Server) const;
	void RedrawNoise(FServer& Server) const;
	void AppendSample(FServer& Server) const;

	FServerSnapshot MakeSnapshot(const FServer& Server) const;
	const FServer* FindServer(FName ServerId) const;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> LoadedTable;

	UPROPERTY(Transient)
	TObjectPtr<UInvestigationStateSubsystem> State;

	FDelegateHandle TagAddedHandle;

	/** In resolver (card) order. */
	TArray<FServer> Servers;

	/** Game seconds since the last sample. */
	double SinceSample = 0.0;

	bool bInitialized = false;
	bool bTestMode = false;
};
