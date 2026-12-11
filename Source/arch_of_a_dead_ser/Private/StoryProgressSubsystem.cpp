#include "StoryProgressSubsystem.h"

#include "ContentTypes.h"
#include "Engine/GameInstance.h"
#include "InvestigationStateSubsystem.h"
#include "ObjectiveSubsystem.h"
#include "TimerManager.h"

#define LOCTEXT_NAMESPACE "StoryProgress"

namespace Story
{
	/** A task is crossed out once its tag is reached. The tag's name is also the task's id. */
	struct FTask
	{
		const TCHAR* Tag;
		FText Text;
		/** Shown under the task while it is the next one to do, except in hardcore mode. */
		FText Hint = FText::GetEmpty();
	};

	struct FChapter
	{
		/** The chapter begins when this tag is reached. */
		const TCHAR* StartTag;
		FText Title;
		TArray<FTask> Tasks;
	};

	const TArray<FChapter>& Chapters()
	{
		static const TArray<FChapter> All = {
			{ TEXT("Incident.Legacy01.Connected"), LOCTEXT("Investigate", "What's wrong with legacy01?"), {
				{ TEXT("Incident.Legacy01.ProcessesSeen"), LOCTEXT("Processes", "See what legacy01 is running"),
					LOCTEXT("ProcessesHint", "The wiki's Server Troubleshooting page has the commands. Once read, they appear in the terminal's notebook.") },
				{ TEXT("Incident.Legacy01.DeletedExeFound"), LOCTEXT("Inspect", "Inspect inventory-sync"),
					LOCTEXT("InspectHint", "Commands marked NEW in the notebook were just discovered. Try them.") },
				{ TEXT("Incident.Legacy01.CleanupRead"), LOCTEXT("Cleanup", "Find out who deleted it: check Dave's computer"),
					LOCTEXT("CleanupHint", "If Dave's computer asks for a password, search around Dave's desk. People here write theirs down.") } } },
			{ TEXT("Incident.Legacy01.CleanupRead"), LOCTEXT("Migrate", "Save inventory-sync before 10:00"), {
				{ TEXT("Incident.Migration.RepositoryFound"), LOCTEXT("Repository", "Find another copy: check Alex's computer") },
				{ TEXT("Incident.Migration.NewServerConnected"), LOCTEXT("NewServer", "Log in to the new server, inv-new01") },
				{ TEXT("Incident.Migration.Deployed"), LOCTEXT("Deploy", "Install inventory-sync on it") },
				{ TEXT("Incident.Migration.DbUnreachable"), LOCTEXT("Test", "Test it") } } },
			{ TEXT("Incident.Migration.DbUnreachable"), LOCTEXT("Unblock", "Something is blocking inv-new01"), {
				{ TEXT("Incident.Migration.SwitchConnected"), LOCTEXT("Switch", "Get into the network switch: check Jeremy's computer") },
				{ TEXT("Incident.Migration.VlanFixed"), LOCTEXT("Vlan", "Move inv-new01 to the right network") },
				{ TEXT("Incident.Migration.Validated"), LOCTEXT("Retest", "Test inventory-sync again") },
				{ TEXT("Incident.Migration.TrafficSwitched"), LOCTEXT("Traffic", "Switch traffic to inv-new01") } } },
			{ TEXT("Incident.Migration.TrafficSwitched"), LOCTEXT("LetGo", "Let legacy01 go"), {
				{ TEXT("Incident.Maintenance.Rebooted"), LOCTEXT("TurnOff", "Turn off legacy01") } } },
		};
		return All;
	}

	/** Reading this mail, on any computer, reaches the tag. */
	const TMap<FName, const TCHAR*>& MailTags()
	{
		static const TMap<FName, const TCHAR*> All = {
			{ TEXT("Dave_DiskCleanup"), TEXT("Incident.Legacy01.CleanupRead") },
			{ TEXT("Alex_FoundCode"), TEXT("Incident.Migration.RepositoryFound") },
		};
		return All;
	}

	FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); }
}

void UStoryProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UInvestigationStateSubsystem* InState = Collection.InitializeDependency<UInvestigationStateSubsystem>();
	Bind(InState, Collection.InitializeDependency<UObjectiveSubsystem>());
}

void UStoryProgressSubsystem::InitializeForTest(UInvestigationStateSubsystem* InState, UObjectiveSubsystem* InObjectives)
{
	Bind(InState, InObjectives);
}

void UStoryProgressSubsystem::Bind(UInvestigationStateSubsystem* InState, UObjectiveSubsystem* InObjectives)
{
	State = InState;
	Objectives = InObjectives;
	if (Objectives)
	{
		HardcoreHandle = Objectives->OnHardcoreChangedNative.AddUObject(this, &ThisClass::HandleHardcoreChanged);
	}
	if (State)
	{
		ContentReadHandle = State->OnContentReadNative.AddUObject(this, &ThisClass::HandleContentRead);
		TagAddedHandle = State->OnTagAddedNative.AddUObject(this, &ThisClass::HandleTagAdded);
		ResetHandle = State->OnResetNative.AddUObject(this, &ThisClass::HandleReset);
	}
}

void UStoryProgressSubsystem::Deinitialize()
{
	HandleReset();
	if (State)
	{
		State->OnContentReadNative.Remove(ContentReadHandle);
		State->OnTagAddedNative.Remove(TagAddedHandle);
		State->OnResetNative.Remove(ResetHandle);
	}
	if (Objectives)
	{
		Objectives->OnHardcoreChangedNative.Remove(HardcoreHandle);
	}
	Super::Deinitialize();
}

void UStoryProgressSubsystem::HandleReset()
{
	Chapter = INDEX_NONE;
	if (const UGameInstance* GameInstance = Cast<UGameInstance>(GetOuter()); GameInstance && GameInstance->GetWorld())
	{
		GameInstance->GetTimerManager().ClearTimer(ChapterTimer);
	}
}

void UStoryProgressSubsystem::HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId)
{
	const TCHAR* const* Tag = ContentType == ContentTypes::Mail ? Story::MailTags().Find(ContentId) : nullptr;
	if (Tag)
	{
		State->AddTag(Story::Tag(*Tag));
	}
}

int32 UStoryProgressSubsystem::GetWantedChapter() const
{
	for (int32 Index = Story::Chapters().Num() - 1; State && Index >= 0; --Index)
	{
		if (State->HasTag(Story::Tag(Story::Chapters()[Index].StartTag)))
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

void UStoryProgressSubsystem::HandleTagAdded(FGameplayTag Tag)
{
	CrossOutTasks();
	if (GetWantedChapter() == Chapter)
	{
		return;
	}
	if (const UGameInstance* GameInstance = Cast<UGameInstance>(GetOuter()); GameInstance && GameInstance->GetWorld())
	{
		GameInstance->GetTimerManager().SetTimer(ChapterTimer, this, &ThisClass::ShowWantedChapter, NextObjectiveDelaySeconds, /*bLoop*/ false);
	}
}

void UStoryProgressSubsystem::ShowWantedChapter()
{
	const int32 Wanted = GetWantedChapter();
	if (Wanted == Chapter || !Objectives || !Story::Chapters().IsValidIndex(Wanted))
	{
		return;
	}
	Chapter = Wanted;
	if (Objectives->IsHardcore())
	{
		// Hardcore: the same "Fix the issue" from the incident to the end, with no steps.
		if (!Objectives->GetTitle().EqualTo(UObjectiveSubsystem::HardcoreTitle()) || Objectives->GetTasks().Num() > 0)
		{
			Objectives->SetObjective(UObjectiveSubsystem::HardcoreTitle());
		}
		return;
	}
	Objectives->SetObjective(Story::Chapters()[Chapter].Title);
	for (const Story::FTask& Task : Story::Chapters()[Chapter].Tasks)
	{
		Objectives->AddTask(FName(Task.Tag), Task.Text);
		if (!Task.Hint.IsEmpty())
		{
			Objectives->SetTaskHint(FName(Task.Tag), Task.Hint);
		}
	}
	CrossOutTasks();
}

void UStoryProgressSubsystem::HandleHardcoreChanged()
{
	if (Chapter != INDEX_NONE)
	{
		// Rebuild the current chapter in the new mode.
		Chapter = INDEX_NONE;
		ShowWantedChapter();
	}
}

void UStoryProgressSubsystem::CrossOutTasks()
{
	if (!Objectives || !Story::Chapters().IsValidIndex(Chapter) || Objectives->IsHardcore())
	{
		return;
	}
	for (const Story::FTask& Task : Story::Chapters()[Chapter].Tasks)
	{
		if (State->HasTag(Story::Tag(Task.Tag)))
		{
			Objectives->CompleteTask(FName(Task.Tag));
		}
	}
}

#undef LOCTEXT_NAMESPACE
