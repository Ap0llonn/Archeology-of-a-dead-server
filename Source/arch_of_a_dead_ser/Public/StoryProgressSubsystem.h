#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "StoryProgressSubsystem.generated.h"

class UInvestigationStateSubsystem;
class UObjectiveSubsystem;

/**
 * The story after the player first logs in to legacy01: reading certain emails reaches story tags, and the HUD
 * objective follows those tags until legacy01 is turned off. UFirstShiftObjective owns everything before that.
 * In hardcore mode the objective stays "Fix the issue", with no steps or hints.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UStoryProgressSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Time to see the last task crossed out before the next objective replaces it. */
	static constexpr float NextObjectiveDelaySeconds = 2.5f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void InitializeForTest(UInvestigationStateSubsystem* InState, UObjectiveSubsystem* InObjectives);

	/** The objective the reached tags call for; INDEX_NONE before the first login to legacy01. */
	int32 GetWantedChapter() const;

	/** Show the wanted objective now. The delay timer calls this; tests call it directly. */
	void ShowWantedChapter();

private:
	UPROPERTY(Transient)
	TObjectPtr<UInvestigationStateSubsystem> State;

	UPROPERTY(Transient)
	TObjectPtr<UObjectiveSubsystem> Objectives;

	int32 Chapter = INDEX_NONE;
	FTimerHandle ChapterTimer;
	FDelegateHandle ContentReadHandle;
	FDelegateHandle TagAddedHandle;
	FDelegateHandle ResetHandle;
	FDelegateHandle HardcoreHandle;

	void Bind(UInvestigationStateSubsystem* InState, UObjectiveSubsystem* InObjectives);
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId);
	void HandleTagAdded(FGameplayTag Tag);
	void HandleReset();
	void HandleHardcoreChanged();
	void CrossOutTasks();
};
