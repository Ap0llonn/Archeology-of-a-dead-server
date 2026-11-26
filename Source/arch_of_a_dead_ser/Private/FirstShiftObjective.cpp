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
const FName UFirstShiftObjective::InvestigateTaskId(TEXT("InvestigateLegacy01"));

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

	Objectives->SetObjective(LOCTEXT("Title", "First shift"));
	Objectives->AddTask(FirstShift::MailTask, LOCTEXT("Mail", "Read the welcome email"));
	Objectives->AddTask(FirstShift::WikiTask, LOCTEXT("Wiki", "Open the internal wiki"));
	Objectives->AddTask(FirstShift::MonitoringTask, LOCTEXT("Monitoring", "Open the monitoring dashboard"));

	ContentReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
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
	}
	ContentReadHandle.Reset();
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
		Objectives->AddTask(InvestigateTaskId, LOCTEXT("Investigate", "Find out why legacy01 is unreachable"));
	}
}

#undef LOCTEXT_NAMESPACE
