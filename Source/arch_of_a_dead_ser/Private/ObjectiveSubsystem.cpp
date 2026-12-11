#include "ObjectiveSubsystem.h"

#include "DeadServerUserSettings.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Debug commands for testing the HUD from the console.
	UObjectiveSubsystem* ObjectivesFor(UWorld* World)
	{
		return World ? UObjectiveSubsystem::Get(World) : nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs SetObjectiveCommand(
		TEXT("Objective.Set"), TEXT("Objective.Set <title...>: replaces the main objective."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UObjectiveSubsystem* Objectives = ObjectivesFor(World))
			{
				Objectives->SetObjective(FText::FromString(FString::Join(Args, TEXT(" "))));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs AddTaskCommand(
		TEXT("Objective.Add"), TEXT("Objective.Add <id> <text...>: adds a task."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UObjectiveSubsystem* Objectives = ObjectivesFor(World);
			if (Objectives && Args.Num() >= 2)
			{
				TArray<FString> Words(Args);
				const FName Id(*Words[0]);
				Words.RemoveAt(0);
				Objectives->AddTask(Id, FText::FromString(FString::Join(Words, TEXT(" "))));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CompleteTaskCommand(
		TEXT("Objective.Complete"), TEXT("Objective.Complete <id>: crosses a task out."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UObjectiveSubsystem* Objectives = ObjectivesFor(World);
			if (Objectives && Args.Num() >= 1)
			{
				Objectives->CompleteTask(FName(*Args[0]));
			}
		}));
}

UObjectiveSubsystem* UObjectiveSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UObjectiveSubsystem>() : nullptr;
}

#define LOCTEXT_NAMESPACE "Objective"

FText UObjectiveSubsystem::HardcoreTitle()
{
	return LOCTEXT("Hardcore", "Fix the issue");
}

#undef LOCTEXT_NAMESPACE

void UObjectiveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	HardcoreHandle = UDeadServerUserSettings::OnHardcoreChanged.AddUObject(this, &ThisClass::HandleHardcoreChanged);
}

void UObjectiveSubsystem::Deinitialize()
{
	UDeadServerUserSettings::OnHardcoreChanged.Remove(HardcoreHandle);
	HardcoreHandle.Reset();
	Super::Deinitialize();
}

bool UObjectiveSubsystem::IsHardcore() const
{
	if (HardcoreOverride.IsSet())
	{
		return HardcoreOverride.GetValue();
	}
	const UDeadServerUserSettings* Settings = UDeadServerUserSettings::Get();
	return Settings && Settings->bHardcore;
}

void UObjectiveSubsystem::HandleHardcoreChanged()
{
	OnHardcoreChangedNative.Broadcast();
	Broadcast();
}

void UObjectiveSubsystem::SetTaskHint(FName Id, FText Hint)
{
	if (FObjectiveTask* Task = Tasks.FindByPredicate([Id](const FObjectiveTask& T) { return T.Id == Id; }))
	{
		Task->Hint = MoveTemp(Hint);
		Broadcast();
	}
}

void UObjectiveSubsystem::SetObjective(FText InTitle)
{
	Title = MoveTemp(InTitle);
	Tasks.Reset();
	Broadcast();
}

void UObjectiveSubsystem::AddTask(FName Id, FText Text)
{
	if (FObjectiveTask* Existing = Tasks.FindByPredicate([Id](const FObjectiveTask& T) { return T.Id == Id; }))
	{
		Existing->Text = MoveTemp(Text);
	}
	else
	{
		FObjectiveTask& Task = Tasks.AddDefaulted_GetRef();
		Task.Id = Id;
		Task.Text = MoveTemp(Text);
	}
	Broadcast();
}

bool UObjectiveSubsystem::CompleteTask(FName Id)
{
	FObjectiveTask* Task = Tasks.FindByPredicate([Id](const FObjectiveTask& T) { return T.Id == Id; });
	if (!Task || Task->bCompleted)
	{
		return false;
	}
	Task->bCompleted = true;
	Broadcast();
	return true;
}

void UObjectiveSubsystem::ClearObjective()
{
	Title = FText::GetEmpty();
	Tasks.Reset();
	Broadcast();
}

int32 UObjectiveSubsystem::GetCompletedCount() const
{
	int32 Count = 0;
	for (const FObjectiveTask& Task : Tasks)
	{
		Count += Task.bCompleted ? 1 : 0;
	}
	return Count;
}

void UObjectiveSubsystem::Broadcast()
{
	OnObjectiveChangedNative.Broadcast();
	OnObjectiveChanged.Broadcast();
}
