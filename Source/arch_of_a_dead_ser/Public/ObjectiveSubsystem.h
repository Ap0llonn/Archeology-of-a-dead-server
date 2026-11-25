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

	/** Replaces the main objective and clears its tasks. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void SetObjective(FText Title);

	/** Adds a task under the objective, or renames it when the Id already exists. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	void AddTask(FName Id, FText Text);

	/** Crosses the task out. Returns true only when it was newly completed. */
	UFUNCTION(BlueprintCallable, Category = "Objective")
	bool CompleteTask(FName Id);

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

	FText Title;
	TArray<FObjectiveTask> Tasks;
};
