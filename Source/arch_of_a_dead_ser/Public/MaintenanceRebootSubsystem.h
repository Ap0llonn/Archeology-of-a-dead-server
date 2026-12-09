#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "MaintenanceRebootSubsystem.generated.h"

class UInvestigationStateSubsystem;
class UShiftClockSubsystem;
class UTerminalBroadcastSubsystem;

/** Story tags of the maintenance-reboot beat (see the Story Email Timeline doc). */
namespace MaintenanceTags
{
	ARCH_OF_A_DEAD_SER_API FGameplayTag NoticeSeen();
	ARCH_OF_A_DEAD_SER_API FGameplayTag CancelReverted();
	ARCH_OF_A_DEAD_SER_API FGameplayTag T60();
	ARCH_OF_A_DEAD_SER_API FGameplayTag Rebooted();
	/** The legacy01 incident begins: starts the 15-minute countdown. */
	ARCH_OF_A_DEAD_SER_API FGameplayTag IncidentStart();
	/** Ray's code found. */
	ARCH_OF_A_DEAD_SER_API FGameplayTag RepositoryFound();
	/** Traffic moved to the replacement server: legacy01 can be turned off. */
	ARCH_OF_A_DEAD_SER_API FGameplayTag TrafficSwitched();
	ARCH_OF_A_DEAD_SER_API FGameplayTag EndingProductionDown();
	ARCH_OF_A_DEAD_SER_API FGameplayTag EndingLegacyRetired();
}

/** Result of a terminal line the maintenance beat understands. */
struct FMaintenanceCommandResult
{
	bool bHandled = false;
	bool bError = false;
	/** The caller prints Text, then calls ScheduleRevert (cancel succeeded, for now). */
	bool bScheduleRevert = false;
	/** The caller prints Text, then calls RebootNow. */
	bool bReboot = false;
	/** The caller prints Text, then calls PowerOff. */
	bool bPowerOff = false;
	FString Text;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMaintenanceDeadlineReached, bool, bProductionSurvived);
DECLARE_MULTICAST_DELEGATE_OneParam(FMaintenanceDeadlineReachedNative, bool);

/**
 * The 10:00 patch-agent reboot of legacy01. Keeps the clock from passing 09:45 until the incident
 * starts, then paces it so 10:00 falls CountdownSeconds later. Schedules the broadcasts, answers the maintenance terminal commands,
 * and loses at the deadline. Once traffic is off legacy01 the clock waits at 09:59 until the player turns legacy01 off, which wins.
 * Either way it reaches Rebooted plus one ending tag.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMaintenanceRebootSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UMaintenanceRebootSubsystem* Get(const UObject* WorldContextObject);

	static constexpr int32 DeadlineMinute = 10 * 60;
	/** The clock waits here if the incident hasn't started yet. */
	static constexpr int32 HoldMinute = 9 * 60 + 45;
	/** Real time the player gets from the start of the incident to the reboot. */
	static constexpr float CountdownSeconds = 15.f * 60.f;
	static constexpr float GuidedSecondsPerMinute = 15.f;
	static constexpr float ExpertSecondsPerMinute = 10.f;
	static constexpr float CancelRevertDelaySeconds = 5.f;
	/** Once traffic is off legacy01 the clock waits here for the player to turn it off. */
	static constexpr int32 PowerOffHoldMinute = DeadlineMinute - 1;

	/** Host the reboot targets. */
	static FName GetHost() { return TEXT("legacy01"); }

	/** Clock pace before the incident. Guided (default): 15 s per minute. Expert: 10 s. The countdown is the same in both. */
	UFUNCTION(BlueprintCallable, Category = "Maintenance")
	void SetExpertPace(bool bExpert);

	UFUNCTION(BlueprintPure, Category = "Maintenance")
	bool HasRebooted() const { return bRebooted; }

	/** Minutes until 10:00, or 0 once it has passed. */
	UFUNCTION(BlueprintPure, Category = "Maintenance")
	int32 GetMinutesRemaining() const;

	/** Lines printed by the terminal on connecting to legacy01 (empty after the reboot). Reaches NoticeSeen. */
	FString TakeConnectNotice();

	/** Handles date, the schedule, cancel and stop-agent commands. Unhandled lines return bHandled false. */
	FMaintenanceCommandResult RunCommand(FName CurrentHost, const FString& Normalized);

	/** Patch agent puts the reboot back: after 5 s the first time, 1 s after that. */
	void ScheduleRevert();

	/** The player typed reboot: same consequences as the 10:00 one, right away. Does nothing once traffic is off legacy01. */
	void RebootNow();

	/** The player turned legacy01 off: wins if traffic is off it, loses otherwise. */
	void PowerOff();

	/** Fired once, when legacy01 goes down. */
	UPROPERTY(BlueprintAssignable, Category = "Maintenance")
	FMaintenanceDeadlineReached OnDeadlineReached;

	FMaintenanceDeadlineReachedNative OnDeadlineReachedNative;

	void InitializeForTest(UShiftClockSubsystem* InClock, UTerminalBroadcastSubsystem* InBroadcasts, UInvestigationStateSubsystem* InState);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TWeakObjectPtr<UShiftClockSubsystem> Clock;
	TWeakObjectPtr<UTerminalBroadcastSubsystem> Broadcasts;
	TWeakObjectPtr<UInvestigationStateSubsystem> State;
	FDelegateHandle MinuteHandle;
	FDelegateHandle TagAddedHandle;
	bool bCountdownStarted = false;
	bool bRebooted = false;
	bool bExpertPace = false;

	void Setup(UShiftClockSubsystem* InClock, UTerminalBroadcastSubsystem* InBroadcasts, UInvestigationStateSubsystem* InState);
	void ScheduleCountdown();
	void ApplyPace();
	void StartCountdown();
	void HandleTagAdded(FGameplayTag Tag);
	void HandleMinute(int32 MinuteOfDay);
	void TakeDown(const TCHAR* LastWords);
	void SendRevert();
	void Reach(FGameplayTag Tag) const;
	bool Has(FGameplayTag Tag) const;
};
