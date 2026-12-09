#include "MaintenanceRebootSubsystem.h"

#include "Engine/World.h"
#include "InvestigationStateSubsystem.h"
#include "ShiftClockSubsystem.h"
#include "TerminalBroadcastSubsystem.h"
#include "TimerManager.h"

namespace MaintenanceTags
{
	static FGameplayTag Request(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }

	FGameplayTag NoticeSeen() { return Request(TEXT("Incident.Maintenance.NoticeSeen")); }
	FGameplayTag CancelReverted() { return Request(TEXT("Incident.Maintenance.CancelReverted")); }
	FGameplayTag T60() { return Request(TEXT("Incident.Maintenance.T60")); }
	FGameplayTag Rebooted() { return Request(TEXT("Incident.Maintenance.Rebooted")); }
	FGameplayTag IncidentStart() { return Request(TEXT("Incident.Legacy01.Start")); }
	FGameplayTag RepositoryFound() { return Request(TEXT("Incident.Migration.RepositoryFound")); }
	FGameplayTag TrafficSwitched() { return Request(TEXT("Incident.Migration.TrafficSwitched")); }
	FGameplayTag EndingProductionDown() { return Request(TEXT("Incident.Ending.ProductionDown")); }
	FGameplayTag EndingLegacyRetired() { return Request(TEXT("Incident.Ending.LegacyRetired")); }
}

namespace
{
	const TCHAR* AgentSender = TEXT("patch-agent");
	/** Shown again after a cancel has already been reverted once. */
	constexpr float RepeatRevertDelaySeconds = 1.f;

	FTerminalBroadcast AgentMessage(const FString& Message)
	{
		FTerminalBroadcast Broadcast;
		Broadcast.Host = UMaintenanceRebootSubsystem::GetHost();
		Broadcast.Sender = AgentSender;
		Broadcast.Message = Message;
		return Broadcast;
	}
}

UMaintenanceRebootSubsystem* UMaintenanceRebootSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UMaintenanceRebootSubsystem>() : nullptr;
}

void UMaintenanceRebootSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UShiftClockSubsystem* InClock = Collection.InitializeDependency<UShiftClockSubsystem>();
	UTerminalBroadcastSubsystem* InBroadcasts = Collection.InitializeDependency<UTerminalBroadcastSubsystem>();
	Setup(InClock, InBroadcasts, UInvestigationStateSubsystem::Get(this));
}

void UMaintenanceRebootSubsystem::Deinitialize()
{
	if (UShiftClockSubsystem* InClock = Clock.Get())
	{
		InClock->OnMinuteChangedNative.Remove(MinuteHandle);
	}
	if (UInvestigationStateSubsystem* InState = State.Get())
	{
		InState->OnTagAddedNative.Remove(TagAddedHandle);
	}
	Super::Deinitialize();
}

void UMaintenanceRebootSubsystem::InitializeForTest(UShiftClockSubsystem* InClock, UTerminalBroadcastSubsystem* InBroadcasts,
	UInvestigationStateSubsystem* InState)
{
	Setup(InClock, InBroadcasts, InState);
}

bool UMaintenanceRebootSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMaintenanceRebootSubsystem::Setup(UShiftClockSubsystem* InClock, UTerminalBroadcastSubsystem* InBroadcasts,
	UInvestigationStateSubsystem* InState)
{
	Clock = InClock;
	Broadcasts = InBroadcasts;
	State = InState;
	ScheduleCountdown();
	ApplyPace();
	if (InClock)
	{
		MinuteHandle = InClock->OnMinuteChangedNative.AddUObject(this, &UMaintenanceRebootSubsystem::HandleMinute);
	}
	if (InState)
	{
		TagAddedHandle = InState->OnTagAddedNative.AddUObject(this, &UMaintenanceRebootSubsystem::HandleTagAdded);
	}
	if (Has(MaintenanceTags::IncidentStart()))
	{
		StartCountdown();
	}
}

void UMaintenanceRebootSubsystem::ScheduleCountdown()
{
	UTerminalBroadcastSubsystem* Channel = Broadcasts.Get();
	if (!Channel)
	{
		return;
	}
	struct FWarning { int32 MinutesBefore; const TCHAR* Text; bool bT60; };
	const FWarning Warnings[] = {
		{ 60, TEXT("The system is going down for reboot in 60 minutes."), true },
		{ 30, TEXT("The system is going down for reboot in 30 minutes."), false },
		{ 15, TEXT("The system is going down for reboot in 15 minutes."), false },
		{ 5, TEXT("The system is going down for reboot in 5 minutes."), false },
		{ 1, TEXT("The system is going down for reboot in 1 minute."), false },
	};
	for (const FWarning& Warning : Warnings)
	{
		FScheduledTerminalBroadcast Scheduled;
		Scheduled.Broadcast = AgentMessage(Warning.Text);
		Scheduled.MinuteOfDay = DeadlineMinute - Warning.MinutesBefore;
		if (Warning.bT60)
		{
			Scheduled.TagOnSend = MaintenanceTags::T60();
		}
		Channel->Schedule(Scheduled);
	}
}

void UMaintenanceRebootSubsystem::SetExpertPace(bool bExpert)
{
	bExpertPace = bExpert;
	ApplyPace();
}

void UMaintenanceRebootSubsystem::ApplyPace()
{
	UShiftClockSubsystem* InClock = Clock.Get();
	if (!InClock || bCountdownStarted)
	{
		return;
	}
	InClock->SetSecondsPerGameMinute(bExpertPace ? ExpertSecondsPerMinute : GuidedSecondsPerMinute);
	InClock->HoldAt(HoldMinute, MaintenanceTags::IncidentStart());
}

void UMaintenanceRebootSubsystem::StartCountdown()
{
	UShiftClockSubsystem* InClock = Clock.Get();
	if (!InClock || bCountdownStarted || bRebooted)
	{
		return;
	}
	bCountdownStarted = true;
	InClock->ClearHold();
	// Restart the current minute so the countdown lasts exactly CountdownSeconds.
	InClock->SetMinuteOfDay(InClock->GetMinuteOfDay());
	InClock->SetSecondsPerGameMinute(CountdownSeconds / FMath::Max(GetMinutesRemaining(), 1));
}

void UMaintenanceRebootSubsystem::HandleTagAdded(FGameplayTag Tag)
{
	if (Tag == MaintenanceTags::IncidentStart())
	{
		StartCountdown();
	}
	else if (Tag == MaintenanceTags::TrafficSwitched())
	{
		if (UShiftClockSubsystem* InClock = Clock.Get())
		{
			InClock->HoldAt(PowerOffHoldMinute, MaintenanceTags::EndingLegacyRetired());
		}
	}
}

int32 UMaintenanceRebootSubsystem::GetMinutesRemaining() const
{
	const UShiftClockSubsystem* InClock = Clock.Get();
	return InClock ? FMath::Max(DeadlineMinute - InClock->GetMinuteOfDay(), 0) : 0;
}

FString UMaintenanceRebootSubsystem::TakeConnectNotice()
{
	if (bRebooted)
	{
		return FString();
	}
	Reach(MaintenanceTags::NoticeSeen());
	return FString::Printf(TEXT("Broadcast message from %s@%s:\nScheduled maintenance (policy SEC-12): reboot at %s.\nNo exception on file for this host."),
		AgentSender, *GetHost().ToString(), *UShiftClockSubsystem::FormatMinuteOfDay(DeadlineMinute).ToString());
}

FMaintenanceCommandResult UMaintenanceRebootSubsystem::RunCommand(FName CurrentHost, const FString& Normalized)
{
	FMaintenanceCommandResult Result;
	const FString Deadline = UShiftClockSubsystem::FormatMinuteOfDay(DeadlineMinute).ToString();

	if (Normalized == TEXT("date") || Normalized == TEXT("time"))
	{
		const UShiftClockSubsystem* InClock = Clock.Get();
		Result.bHandled = true;
		Result.Text = FString::Printf(TEXT("Mon %s"), InClock ? *InClock->GetTimeText().ToString() : TEXT("--:--"));
		if (!bRebooted && Has(MaintenanceTags::NoticeSeen()))
		{
			Result.Text += FString::Printf(TEXT("\nScheduled reboot of %s at %s (in %d min)."),
				*GetHost().ToString(), *Deadline, GetMinutesRemaining());
		}
		return Result;
	}

	if (CurrentHost != GetHost())
	{
		return Result;
	}

	static const TSet<FString> ShowSchedule = { TEXT("shutdown --show"), TEXT("maintenance"), TEXT("schedule") };
	static const TSet<FString> Cancel = { TEXT("shutdown -c"), TEXT("cancel reboot") };
	static const TSet<FString> Reboot = { TEXT("reboot"), TEXT("restart"), TEXT("sudo reboot"), TEXT("shutdown -r now"),
		TEXT("restart legacy01"), TEXT("reboot legacy01") };
	static const TSet<FString> TurnOff = { TEXT("poweroff"), TEXT("power off"), TEXT("turn off"), TEXT("shutdown"), TEXT("shut down"), TEXT("halt"),
		TEXT("sudo poweroff"), TEXT("sudo shutdown"), TEXT("shutdown now"), TEXT("shutdown -h now"), TEXT("sudo shutdown now"), TEXT("sudo shutdown -h now"),
		TEXT("poweroff legacy01"), TEXT("power off legacy01"), TEXT("turn off legacy01"), TEXT("shutdown legacy01"), TEXT("shut down legacy01") };
	static const TSet<FString> StopAgent = { TEXT("systemctl stop patch-agent"), TEXT("stop patch-agent"),
		TEXT("kill patch-agent"), TEXT("pkill patch-agent"), TEXT("killall patch-agent") };

	if (ShowSchedule.Contains(Normalized))
	{
		Result.bHandled = true;
		if (bRebooted)
		{
			Result.Text = TEXT("No reboot scheduled.");
			return Result;
		}
		Reach(MaintenanceTags::NoticeSeen());
		Result.Text = FString::Printf(TEXT("Reboot scheduled for %s by patch-agent (policy SEC-12).\nNo exception on file for %s."),
			*Deadline, *GetHost().ToString());
	}
	else if (Cancel.Contains(Normalized))
	{
		Result.bHandled = true;
		Result.Text = bRebooted ? TEXT("No reboot scheduled.") : TEXT("Shutdown cancelled.");
		Result.bScheduleRevert = !bRebooted;
	}
	else if (Reboot.Contains(Normalized))
	{
		Result.bHandled = true;
		if (Has(MaintenanceTags::TrafficSwitched()))
		{
			Result.Text = TEXT("Nothing runs here anymore. No need to come back: poweroff");
			return Result;
		}
		Result.bReboot = !bRebooted;
		Result.Text = FString::Printf(TEXT("Rebooting %s..."), *GetHost().ToString());
	}
	else if (TurnOff.Contains(Normalized))
	{
		Result.bHandled = true;
		Result.bPowerOff = !bRebooted;
		Result.Text = FString::Printf(TEXT("Turning off %s..."), *GetHost().ToString());
		if (Has(MaintenanceTags::TrafficSwitched()))
		{
			Result.Text += TEXT("\nUp 3652 days. Goodbye.");
		}
	}
	else if (StopAgent.Contains(Normalized))
	{
		Result.bHandled = true;
		Result.bError = true;
		Result.Text = TEXT("Permission denied: patch-agent is protected by policy SEC-12.");
	}
	return Result;
}

void UMaintenanceRebootSubsystem::ScheduleRevert()
{
	if (bRebooted)
	{
		return;
	}
	const float Delay = Has(MaintenanceTags::CancelReverted()) ? RepeatRevertDelaySeconds : CancelRevertDelaySeconds;
	UWorld* World = GetWorld();
	if (!World)
	{
		SendRevert();
		return;
	}
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &UMaintenanceRebootSubsystem::SendRevert), Delay, false);
}

void UMaintenanceRebootSubsystem::SendRevert()
{
	if (bRebooted)
	{
		return;
	}
	if (UTerminalBroadcastSubsystem* Channel = Broadcasts.Get())
	{
		Channel->Broadcast(AgentMessage(FString::Printf(
			TEXT("Policy SEC-12 enforced. Host skipped its maintenance window.\nReboot rescheduled: %s."),
			*UShiftClockSubsystem::FormatMinuteOfDay(DeadlineMinute).ToString())));
	}
	Reach(MaintenanceTags::CancelReverted());
}

void UMaintenanceRebootSubsystem::HandleMinute(int32 MinuteOfDay)
{
	if (MinuteOfDay >= DeadlineMinute)
	{
		RebootNow();
	}
}

void UMaintenanceRebootSubsystem::RebootNow()
{
	if (!Has(MaintenanceTags::TrafficSwitched()))
	{
		TakeDown(TEXT("The system is going down for reboot NOW!"));
	}
}

void UMaintenanceRebootSubsystem::PowerOff()
{
	TakeDown(TEXT("The system is going down for power off NOW!"));
}

void UMaintenanceRebootSubsystem::TakeDown(const TCHAR* LastWords)
{
	if (bRebooted)
	{
		return;
	}
	bRebooted = true;
	if (UTerminalBroadcastSubsystem* Channel = Broadcasts.Get())
	{
		Channel->Broadcast(AgentMessage(LastWords));
	}
	const bool bSurvived = Has(MaintenanceTags::TrafficSwitched());
	Reach(MaintenanceTags::Rebooted());
	Reach(bSurvived ? MaintenanceTags::EndingLegacyRetired() : MaintenanceTags::EndingProductionDown());
	OnDeadlineReachedNative.Broadcast(bSurvived);
	OnDeadlineReached.Broadcast(bSurvived);
}

void UMaintenanceRebootSubsystem::Reach(FGameplayTag Tag) const
{
	if (UInvestigationStateSubsystem* InState = State.Get())
	{
		InState->AddTag(Tag);
	}
}

bool UMaintenanceRebootSubsystem::Has(FGameplayTag Tag) const
{
	const UInvestigationStateSubsystem* InState = State.Get();
	return InState && InState->HasTag(Tag);
}
