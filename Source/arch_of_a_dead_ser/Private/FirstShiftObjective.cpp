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
const FName UFirstShiftObjective::IncidentStartTag(TEXT("Incident.Legacy01.Start"));
const FName UFirstShiftObjective::ConnectedTag(TEXT("Incident.Legacy01.Connected"));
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
}

void UFirstShiftObjective::BeginShift()
{
	bIncidentScheduled = false;
	GetGameInstance()->GetTimerManager().ClearTimer(IncidentTimer);
	if (UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>())
	{
		Objectives->SetObjective(LOCTEXT("Title", "First shift"));
		Objectives->AddTask(FirstShift::MailTask, LOCTEXT("Mail", "Read the welcome email"));
		Objectives->AddTask(FirstShift::WikiTask, LOCTEXT("Wiki", "Open the internal wiki"));
		Objectives->AddTask(FirstShift::MonitoringTask, LOCTEXT("Monitoring", "Open the monitoring dashboard"));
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
	ContentReadHandle.Reset();
	TagAddedHandle.Reset();
	ResetHandle.Reset();
	Super::Deinitialize();
}

void UFirstShiftObjective::HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)
{
	UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>();
	if (!Objectives)
	{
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
	UGameInstance* GameInstance = GetGameInstance();
	if (UInvestigationStateSubsystem* State = GameInstance->GetSubsystem<UInvestigationStateSubsystem>())
	{
		State->AddTag(FGameplayTag::RequestGameplayTag(IncidentStartTag));
	}
	if (UObjectiveSubsystem* Objectives = GameInstance->GetSubsystem<UObjectiveSubsystem>())
	{
		Objectives->SetObjective(LOCTEXT("IncidentTitle", "legacy01 unreachable"));
		Objectives->AddTask(AccessLegacy01TaskId, LOCTEXT("AccessLegacy01", "Access legacy01"));
		// The player may already have logged in before the incident started.
		UInvestigationStateSubsystem* State = GameInstance->GetSubsystem<UInvestigationStateSubsystem>();
		if (State && State->HasTag(FGameplayTag::RequestGameplayTag(ConnectedTag, /*ErrorIfNotFound*/ false)))
		{
			Objectives->CompleteTask(AccessLegacy01TaskId);
		}
	}
}

void UFirstShiftObjective::HandleTagAdded(FGameplayTag Tag)
{
	if (Tag.GetTagName() != ConnectedTag)
	{
		return;
	}
	if (UObjectiveSubsystem* Objectives = GetGameInstance()->GetSubsystem<UObjectiveSubsystem>())
	{
		Objectives->CompleteTask(AccessLegacy01TaskId);
	}
}

#undef LOCTEXT_NAMESPACE
