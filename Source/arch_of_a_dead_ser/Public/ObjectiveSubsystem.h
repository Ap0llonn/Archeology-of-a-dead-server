#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ObjectiveSubsystem.generated.h"

USTRUCT(BlueprintType)
struct FObjectiveTask
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	FName Id;

	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	FText Text;

	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	bool bCompleted = false;

	/** A nudge shown under the task while it is the next one to do. Hidden in hardcore mode. */
	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	FText Hint;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FObjectiveChanged);
DECLARE_MULTICAST_DELEGATE(FObjectiveChangedNative);

/** The player's current main objective and its tasks, shown by UObjectiveHudWidget. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UObjectiveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UObjectiveSubsystem* Get(const UObject* WorldContextObject);

	/** The only objective hardcore mode shows once the first shift is over. */
	static FText HardcoreTitle();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Hardcore mode (UDeadServerUserSettings::bHardcore): no hints, and "Fix the issue" instead of steps. */
	UFUNCTION(BlueprintPure, Category = "Objective")
	bool IsHardcore() const;

	/** Tests pin the mode so the player's own setting can't change the result. */
	void SetHardcoreForTest(bool bValue) { HardcoreOverride = bValue; }

	/** Raised after the hardcore setting changes, before the HUD is refreshed. Objective owners rebuild here. */
	FSimpleMulticastDelegate OnHardcoreChangedNative;

	/** Replaces the main objective and clears its tasks. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void SetObjective(FText Title);

	/** Adds a task under the objective, or renames it when the Id already exists. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void AddTask(FName Id, FText Text);

	/** Crosses the task out. Returns true only when it was newly completed. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	bool CompleteTask(FName Id);

	/** Sets the hint shown under a task while it is the next one to do. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void SetTaskHint(FName Id, FText Hint);

	UFUNCTION(BlueprintCallable, Category = "Objective")
	void ClearObjective();

	UFUNCTION(BlueprintPure, Category = "Objective")
	const FText& GetTitle() const { return Title; }

	UFUNCTION(BlueprintPure, Category = "Objective")
	const TArray<FObjectiveTask>& GetTasks() const { return Tasks; }

	UFUNCTION(BlueprintPure, Category = "Objective")
	bool HasObjective() const { return !Title.IsEmpty(); }

	UFUNCTION(BlueprintPure, Category = "Objective")
	int32 GetCompletedCount() const;

	UPROPERTY(BlueprintAssignable, Category = "Objective")
	FObjectiveChanged OnObjectiveChanged;

	FObjectiveChangedNative OnObjectiveChangedNative;

private:
	void Broadcast();
	void HandleHardcoreChanged();

	FText Title;
	TOptional<bool> HardcoreOverride;
	FDelegateHandle HardcoreHandle;
	TArray<FObjectiveTask> Tasks;
};
