#include "TerminalOsComponent.h"

#include "ContentTypes.h"
#include "DeadServerUserSettings.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "MaintenanceRebootSubsystem.h"
#include "TerminalBroadcastSubsystem.h"
#include "TerminalInterpreter.h"

namespace
{
	const FName LocalHost = TEXT("Local");
}

void UTerminalOsComponent::BeginPlay()
{
	Super::BeginPlay();
	Bind(UInvestigationStateSubsystem::Get(this));
	ListenToBroadcasts(UTerminalBroadcastSubsystem::Get(this));
	UseMaintenance(UMaintenanceRebootSubsystem::Get(this));
	// Switching hardcore mid-game hides or brings back the notebook at once.
	HardcoreHandle = UDeadServerUserSettings::OnHardcoreChanged.AddWeakLambda(this, [this]() { BroadcastNotebook(); });
	Boot();
}

void UTerminalOsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Unbind();
	StopListeningToBroadcasts();
	UDeadServerUserSettings::OnHardcoreChanged.Remove(HardcoreHandle);
	HardcoreHandle.Reset();
	Super::EndPlay(EndPlayReason);
}

void UTerminalOsComponent::InitializeForTest(UDataTable* InCommands, UDataTable* InHosts, UInvestigationStateSubsystem* InState)
{
	Commands = InCommands;
	Hosts = InHosts;
	Bind(InState);
	Boot();
}

void UTerminalOsComponent::SetHardcoreForTest(bool bValue)
{
	HardcoreOverride = bValue;
	BroadcastNotebook();
}

bool UTerminalOsComponent::IsHardcore() const
{
	if (HardcoreOverride.IsSet())
	{
		return HardcoreOverride.GetValue();
	}
	const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	return Settings && Settings->bHardcore;
}

void UTerminalOsComponent::Bind(UInvestigationStateSubsystem* InState)
{
	Unbind();
	State = InState;
	if (State)
	{
		ContentReadHandle = State->OnContentReadNative.AddWeakLambda(this, [this](FName, FName, FGameplayTag) { HandleStateChanged(); });
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &UTerminalOsComponent::HandleTagAdded);
	}
}

void UTerminalOsComponent::Unbind()
{
	if (State)
	{
		State->OnContentReadNative.Remove(ContentReadHandle);
		State->OnTagAddedNative.Remove(TagAddedHandle);
	}
	ContentReadHandle.Reset();
	TagAddedHandle.Reset();
	State = nullptr;
}

void UTerminalOsComponent::ListenToBroadcasts(UTerminalBroadcastSubsystem* InBroadcasts)
{
	StopListeningToBroadcasts();
	if (InBroadcasts)
	{
		Broadcasts = InBroadcasts;
		BroadcastHandle = InBroadcasts->OnBroadcastNative.AddUObject(this, &UTerminalOsComponent::HandleBroadcast);
	}
}

void UTerminalOsComponent::StopListeningToBroadcasts()
{
	if (UTerminalBroadcastSubsystem* Channel = Broadcasts.Get())
	{
		Channel->OnBroadcastNative.Remove(BroadcastHandle);
	}
	Broadcasts.Reset();
	BroadcastHandle.Reset();
}

void UTerminalOsComponent::HandleBroadcast(const FTerminalBroadcast& Broadcast)
{
	// Like wall(1): only sessions logged in to that host see it. The local console hears nothing.
	if (CurrentHost == LocalHost || Broadcast.Host != CurrentHost)
	{
		return;
	}
	AddLine(FString(), ETerminalLineKind::Broadcast);
	AddLine(FString::Printf(TEXT("Broadcast message from %s@%s:"), *Broadcast.Sender, *CurrentHost.ToString()), ETerminalLineKind::Broadcast);
	AddLines(Broadcast.Message, ETerminalLineKind::Broadcast);
	AddLine(FString(), ETerminalLineKind::Broadcast);
	BroadcastTranscript();
}

void UTerminalOsComponent::HandleTagAdded(FGameplayTag Tag)
{
	if (Tag == MaintenanceTags::Rebooted() && CurrentHost == UMaintenanceRebootSubsystem::GetHost())
	{
		AddLine(FString::Printf(TEXT("Connection to %s closed by remote host."), *CurrentHost.ToString()), ETerminalLineKind::System);
		CurrentHost = LocalHost;
		BroadcastTranscript();
	}
	HandleStateChanged();
}

void UTerminalOsComponent::UseMaintenance(UMaintenanceRebootSubsystem* InMaintenance)
{
	Maintenance = InMaintenance;
}

bool UTerminalOsComponent::TryMaintenanceCommand(const FString& Normalized)
{
	UMaintenanceRebootSubsystem* Reboot = Maintenance.Get();
	if (!Reboot)
	{
		return false;
	}
	const FMaintenanceCommandResult Result = Reboot->RunCommand(CurrentHost, Normalized);
	if (!Result.bHandled)
	{
		return false;
	}
	AddLines(Result.Text, Result.bError ? ETerminalLineKind::Error : ETerminalLineKind::Output);
	if (Result.bScheduleRevert)
	{
		BroadcastTranscript();
		Reboot->ScheduleRevert();
	}
	if (Result.bReboot)
	{
		Reboot->RebootNow();
	}
	if (Result.bPowerOff)
	{
		Reboot->PowerOff();
	}
	return true;
}

void UTerminalOsComponent::HandleStateChanged()
{
	BroadcastNotebook();
}

void UTerminalOsComponent::BroadcastTranscript()
{
	OnTranscriptChanged.Broadcast();
	OnTranscriptChangedNative.Broadcast();
}

void UTerminalOsComponent::BroadcastNotebook()
{
	OnNotebookChanged.Broadcast();
	OnNotebookChangedNative.Broadcast();
}

void UTerminalOsComponent::AddLine(const FString& Text, ETerminalLineKind Kind)
{
	FTerminalLine Line;
	Line.Text = FText::FromString(Text);
	Line.Kind = Kind;
	Transcript.Add(Line);
}

void UTerminalOsComponent::AddLines(const FString& Text, ETerminalLineKind Kind)
{
	TArray<FString> Parts;
	Text.ParseIntoArray(Parts, TEXT("\n"), false);
	for (FString& Part : Parts)
	{
		Part.RemoveFromEnd(TEXT("\r"));
		AddLine(Part, Kind);
	}
}

void UTerminalOsComponent::Boot()
{
	Transcript.Reset();
	CurrentHost = LocalHost;
	PendingHost = NAME_None;
	bAwaitingPassword = false;
	AddLine(TEXT("BCL server room console. Type 'help' to get started."), ETerminalLineKind::System);
	BroadcastTranscript();
	BroadcastNotebook();
}

FString UTerminalOsComponent::GetPrompt() const
{
	if (CurrentHost == LocalHost)
	{
		return FString::Printf(TEXT("%s@%s:~$ "), *UserName, *LocalHostName);
	}
	return FString::Printf(TEXT("%s$ "), *CurrentHost.ToString());
}

TArray<FTerminalNotebookEntry> UTerminalOsComponent::GetNotebook() const
{
	if (!State || IsHardcore())
	{
		return {};
	}
	return TerminalInterpreter::BuildNotebook(Commands, CurrentHost, *State);
}

void UTerminalOsComponent::ConnectTo(FName Host, const FTerminalHost& Row)
{
	CurrentHost = Host;
	PendingHost = NAME_None;
	bAwaitingPassword = false;
	AddLine(FString::Printf(TEXT("Connected to %s."), *Host.ToString()), ETerminalLineKind::System);
	if (!Row.Banner.IsEmpty())
	{
		AddLines(Row.Banner.ToString(), ETerminalLineKind::System);
	}
	if (UMaintenanceRebootSubsystem* Reboot = Maintenance.Get(); Reboot && Host == UMaintenanceRebootSubsystem::GetHost())
	{
		const FString Notice = Reboot->TakeConnectNotice();
		if (!Notice.IsEmpty())
		{
			AddLine(FString(), ETerminalLineKind::Broadcast);
			AddLines(Notice, ETerminalLineKind::Broadcast);
		}
	}
	BroadcastNotebook();
}

void UTerminalOsComponent::TryConnect(const FString& Target)
{
	if (CurrentHost != LocalHost)
	{
		AddLine(FString::Printf(TEXT("Already connected to %s. Type 'disconnect' first."), *CurrentHost.ToString()), ETerminalLineKind::Error);
		return;
	}
	const FName HostKey(*Target);
	const FTerminalHost* Row = (Hosts && State) ? Hosts->FindRow<FTerminalHost>(HostKey, TEXT("TerminalOs"), false) : nullptr;
	// ArrivalTag gates visibility: the host does not exist for the player until it is reached.
	if (!Row || (Row->ArrivalTag.IsValid() && !State->HasTag(Row->ArrivalTag)))
	{
		AddLine(FString::Printf(TEXT("Host not found: %s."), *Target), ETerminalLineKind::Error);
		return;
	}
	if (Row->Access == ETerminalHostAccess::Denied)
	{
		AddLine(TEXT("Access denied: unauthorized."), ETerminalLineKind::Error);
		return;
	}
	if (Row->UnlockTag.IsValid() && State->HasTag(Row->UnlockTag))
	{
		ConnectTo(HostKey, *Row);
		return;
	}
	PendingHost = HostKey;
	bAwaitingPassword = true;
	AddLine(TEXT("Password:"), ETerminalLineKind::System);
}

void UTerminalOsComponent::HandlePassword(const FString& Raw)
{
	const FName HostKey = PendingHost;
	PendingHost = NAME_None;
	bAwaitingPassword = false;
	const FTerminalHost* Row = (Hosts && State) ? Hosts->FindRow<FTerminalHost>(HostKey, TEXT("TerminalOs"), false) : nullptr;
	if (Row && TerminalInterpreter::PasswordsMatch(Raw, Row->Password))
	{
		if (Row->UnlockTag.IsValid())
		{
			State->AddTag(Row->UnlockTag);
		}
		ConnectTo(HostKey, *Row);
	}
	else
	{
		AddLine(TEXT("Access denied."), ETerminalLineKind::Error);
	}
	BroadcastTranscript();
}

void UTerminalOsComponent::SubmitInput(const FString& Raw)
{
	if (bAwaitingPassword)
	{
		HandlePassword(Raw);
		return;
	}

	AddLine(GetPrompt() + Raw.TrimStartAndEnd(), ETerminalLineKind::Input);
	const FString Norm = TerminalInterpreter::Normalize(Raw);
	if (Norm.IsEmpty())
	{
		BroadcastTranscript();
		return;
	}

	FName Id = NAME_None;
	const FTerminalCommand* Row = nullptr;
	if (State && Commands)
	{
		Id = TerminalInterpreter::FindCommand(Commands, CurrentHost, Norm);
		if (!Id.IsNone())
		{
			Row = Commands->FindRow<FTerminalCommand>(Id, TEXT("TerminalOs"), false);
		}
	}
	// Decided before this run reaches any tag, so a command never reacts to itself.
	const bool bAllowed = Row && TerminalInterpreter::IsAllowed(*Row, *State);
	const bool bAlt = Row && TerminalInterpreter::UsesAlt(*Row, *State);
	const FText Output = !Row ? FText::GetEmpty() : bAllowed ? TerminalInterpreter::ResolveOutput(*Row, *State) : Row->BlockedOutput;
	if (bAllowed)
	{
		State->MarkContentRead(ContentTypes::Command, Id, FGameplayTag());
		State->MarkContentRead(ContentTypes::TerminalUsed, Id, FGameplayTag());
		for (const FName& Revealed : Row->RevealsCommands)
		{
			State->MarkContentRead(ContentTypes::Command, Revealed, FGameplayTag());
		}
		if (bAlt)
		{
			for (const FName& Revealed : Row->AltRevealsCommands)
			{
				State->MarkContentRead(ContentTypes::Command, Revealed, FGameplayTag());
			}
		}
		State->AddTag(bAlt && Row->AltReachesTag.IsValid() ? Row->AltReachesTag : Row->ReachesTag);
	}

	if (Norm == TEXT("help") && IsHardcore())
	{
		AddLine(TEXT("Hardcore mode: no command list. Find the commands yourself."), ETerminalLineKind::Output);
	}
	else if (Norm == TEXT("help"))
	{
		for (const FTerminalNotebookEntry& Entry : GetNotebook())
		{
			AddLine(FString::Printf(TEXT("  %s  %s"), *Entry.Command, *Entry.Description.ToString()), ETerminalLineKind::Output);
		}
		AddLine(TEXT("Other commands may work if you know them."), ETerminalLineKind::Output);
	}
	else if (Norm == TEXT("clear"))
	{
		Transcript.Reset();
	}
	else if (Norm == TEXT("hostname"))
	{
		AddLine(CurrentHost == LocalHost ? LocalHostName : CurrentHost.ToString(), ETerminalLineKind::Output);
	}
	else if (Norm == TEXT("whoami"))
	{
		AddLine(UserName, ETerminalLineKind::Output);
	}
	else if (Norm == TEXT("connect") || Norm == TEXT("ssh"))
	{
		AddLine(TEXT("Usage: connect <server>"), ETerminalLineKind::Error);
	}
	else if (Norm.StartsWith(TEXT("connect ")) || Norm.StartsWith(TEXT("ssh ")))
	{
		int32 Space = INDEX_NONE;
		Norm.FindChar(TEXT(' '), Space);
		TryConnect(Norm.Mid(Space + 1));
	}
	else if (Norm == TEXT("disconnect") || Norm == TEXT("exit") || Norm == TEXT("logout"))
	{
		if (CurrentHost == LocalHost)
		{
			AddLine(TEXT("Not connected to a server."), ETerminalLineKind::Error);
		}
		else
		{
			AddLine(FString::Printf(TEXT("Connection to %s closed."), *CurrentHost.ToString()), ETerminalLineKind::System);
			CurrentHost = LocalHost;
			BroadcastNotebook();
		}
	}
	else if (TryMaintenanceCommand(Norm))
	{
	}
	else if (Row && State)
	{
		AddLines(Output.ToString(), bAllowed ? ETerminalLineKind::Output : ETerminalLineKind::Error);
	}
	else
	{
		AddLine(IsHardcore() ? TEXT("Command not recognized.") : TEXT("Command not recognized. Type 'help' to see available commands."),
			ETerminalLineKind::Error);
	}
	BroadcastTranscript();
}
