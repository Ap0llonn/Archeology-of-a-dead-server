#include "FirstShiftObjective.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"
#include "InvestigationStateSubsystem.h"
#include "ObjectiveSubsystem.h"

#define LOCTEXT_NAMESPACE "FirstShiftObjective"

const FName UFirstShiftObjective::WelcomeMailId(TEXT("Welcome_Nicolas"));
const FName UFirstShiftObjective::WikiAppId(TEXT("Wiki"));
const FName UFirstShiftObjective::MonitoringAppId(TEXT("Monitoring"));
const FName UFirstShiftObjective::CredentialsMailId(TEXT("Dan_Legacy01Access"));
const FName UFirstShiftObjective::TerminalAppId(TEXT("Terminal"));
const FName UFirstShiftObjective::IncidentStartTag(TEXT("Incident.Legacy01.Start"));
const FName UFirstShiftObjective::ConnectedTag(TEXT("Incident.Legacy01.Connected"));
const FName UFirstShiftObjective::FindCredentialsTaskId(TEXT("FindCredentials"));
const FName UFirstShiftObjective::OpenTerminalTaskId(TEXT("OpenTerminal"));
const FName UFirstShiftObjective::AccessLegacy01TaskId(TEXT("AccessLegacy01"));

namespace FirstShift
{
	const FName MailTask(TEXT("WelcomeMail"));
	const FName WikiTask(TEXT("Wiki"));
	const FName MonitoringTask(TEXT("Monitoring"));
}

void UFirstShiftObjective::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UObjectiveSubsystem* Objectives = Collection.InitializeDependency<UObjectiveSubsystem>();
	UInvestigationStateSubsystem* State = Collection.InitializeDependency<UInvestigationStateSubsystem>();
	if (!Objectives || !State)
	{
		return;
	}

	BeginShift();
	ContentReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
	TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
	ResetHandle = State->OnResetNative.AddUObject(this, &ThisClass::BeginShift);
	HardcoreHandle = Objectives->OnHardcoreChangedNative.AddUObject(this, &ThisClass::HandleHardcoreChanged);
}

void UFirstShiftObjective::BeginShift()
{
	bIncidentScheduled = false;
	bIncidentShown = false;
	GetGameInstance()->GetTimerManager().ClearTimer(IncidentTimer);
	if (UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>())
	{
		Objectives->SetObjective(LOCTEXT("Title", "First shift"));
		Objectives->AddTask(FirstShift::MailTask, LOCTEXT("Mail", "Read the welcome email"));
		Objectives->SetTaskHint(FirstShift::MailTask,
			LOCTEXT("MailHint", "Find the desk with your name on it, sit at its computer and open Mail."));
		Objectives->AddTask(FirstShift::WikiTask, LOCTEXT("Wiki", "Open the internal wiki"));
		Objectives->SetTaskHint(FirstShift::WikiTask,
			LOCTEXT("WikiHint", "Open Wiki from the desktop. The New Hire Guide is a good place to start."));
		Objectives->AddTask(FirstShift::MonitoringTask, LOCTEXT("Monitoring", "Open the monitoring dashboard"));
		Objectives->SetTaskHint(FirstShift::MonitoringTask,
			LOCTEXT("MonitoringHint", "Open Monitoring from the desktop. Green is good. Watch for anything that isn't."));
	}
}

void UFirstShiftObjective::Deinitialize()
{
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(IncidentTimer);
	}
	if (UInvestigationStateSubsystem* State = GetGameInstance()->GetSubsystem<UInvestigationStateSubsystem>())
	{
		State->OnContentReadNative.Remove(ContentReadHandle);
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnResetNative.Remove(ResetHandle);
	}
	if (UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>())
	{
		Objectives->OnHardcoreChangedNative.Remove(HardcoreHandle);
	}
	ContentReadHandle.Reset();
	TagAddedHandle.Reset();
	ResetHandle.Reset();
	HardcoreHandle.Reset();
	Super::Deinitialize();
}

void UFirstShiftObjective::HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)
{
	UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>();
	if (!Objectives)
	{
		return;
	}
	if (bIncidentShown)
	{
		CrossOutIncidentTasks();
		return;
	}
	if (ContentType == ContentTypes::Mail && ContentId == WelcomeMailId)
	{
		Objectives->CompleteTask(FirstShift::MailTask);
	}
	else if (ContentType == ContentTypes::App && ContentId == WikiAppId)
	{
		Objectives->CompleteTask(FirstShift::WikiTask);
	}
	else if (ContentType == ContentTypes::App && ContentId == MonitoringAppId)
	{
		Objectives->CompleteTask(FirstShift::MonitoringTask);
	}

	const bool bFirstShiftDone = !bIncidentScheduled && Objectives->GetTasks().Num() > 0
		&& Objectives->GetCompletedCount() == Objectives->GetTasks().Num();
	if (bFirstShiftDone)
	{
		bIncidentScheduled = true;
		GetGameInstance()->GetTimerManager().SetTimer(IncidentTimer, this, &ThisClass::StartLegacy01Incident,
			IncidentDelaySeconds, /*bLoop*/ false);
	}
}

void UFirstShiftObjective::StartLegacy01Incident()
{
	if (UInvestigationStateSubsystem* State = GetGameInstance()->GetSubsystem<UInvestigationStateSubsystem>())
	{
		State->AddTag(FGameplayTag::RequestGameplayTag(IncidentStartTag));
	}
	ShowIncidentObjective();
}

void UFirstShiftObjective::ShowIncidentObjective()
{
	UGameInstance* GameInstance = GetGameInstance();
	UObjectiveSubsystem* Objectives = GameInstance->GetSubsystem<UObjectiveSubsystem>();
	if (!Objectives)
	{
		return;
	}
	bIncidentShown = true;
	if (Objectives->IsHardcore())
	{
		// Hardcore: no steps and no hints from here to the end.
		Objectives->SetObjective(UObjectiveSubsystem::HardcoreTitle());
		return;
	}
	Objectives->SetObjective(LOCTEXT("IncidentTitle", "legacy01 unreachable"));
	Objectives->AddTask(FindCredentialsTaskId, LOCTEXT("FindCredentials", "Find the credentials"));
	Objectives->SetTaskHint(FindCredentialsTaskId,
		LOCTEXT("FindCredentialsHint", "Dan has been here longer than anyone. Look through the old emails on Dan's computer."));
	Objectives->AddTask(OpenTerminalTaskId, LOCTEXT("OpenTerminal", "Open the server room terminal"));
	Objectives->SetTaskHint(OpenTerminalTaskId,
		LOCTEXT("OpenTerminalHint", "Only the server room console reaches legacy01. Nicolas's welcome email says where your access card is."));
	Objectives->AddTask(AccessLegacy01TaskId, LOCTEXT("AccessLegacy01", "Connect to legacy01"));
	Objectives->SetTaskHint(AccessLegacy01TaskId,
		LOCTEXT("AccessLegacy01Hint", "At the terminal, type connect legacy01, then the password you found."));
	// The player may already have done some of it before the incident started.
	CrossOutIncidentTasks();
}

void UFirstShiftObjective::CrossOutIncidentTasks()
{
	UGameInstance* GameInstance = GetGameInstance();
	UObjectiveSubsystem* Objectives = GameInstance->GetSubsystem<UObjectiveSubsystem>();
	const UInvestigationStateSubsystem* State = GameInstance->GetSubsystem<UInvestigationStateSubsystem>();
	if (!Objectives || !State || Objectives->IsHardcore())
	{
		return;
	}
	// Connecting proves the earlier steps were done, even if the player guessed the password.
	const bool bConnected = State->HasTag(FGameplayTag::RequestGameplayTag(ConnectedTag, /*ErrorIfNotFound*/ false));
	if (bConnected || State->IsContentReadAnywhere(ContentTypes::Mail, CredentialsMailId))
	{
		Objectives->CompleteTask(FindCredentialsTaskId);
	}
	if (bConnected || State->IsContentReadAnywhere(ContentTypes::App, TerminalAppId))
	{
		Objectives->CompleteTask(OpenTerminalTaskId);
	}
	if (bConnected)
	{
		Objectives->CompleteTask(AccessLegacy01TaskId);
	}
}

void UFirstShiftObjective::HandleTagAdded(FGameplayTag Tag)
{
	if (bIncidentShown && Tag.GetTagName() == ConnectedTag)
	{
		CrossOutIncidentTasks();
	}
}

void UFirstShiftObjective::HandleHardcoreChanged()
{
	// After the first login, UStoryProgressSubsystem owns the objective and rebuilds it itself.
	const UInvestigationStateSubsystem* State = GetGameInstance()->GetSubsystem<UInvestigationStateSubsystem>();
	const bool bConnected = State && State->HasTag(FGameplayTag::RequestGameplayTag(ConnectedTag, /*ErrorIfNotFound*/ false));
	if (bIncidentShown && !bConnected)
	{
		ShowIncidentObjective();
	}
}

#undef LOCTEXT_NAMESPACE
