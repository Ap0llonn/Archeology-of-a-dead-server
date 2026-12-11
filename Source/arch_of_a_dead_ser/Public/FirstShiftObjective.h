#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FirstShiftObjective.generated.h"

/**
 * The game's first objective, "First shift": read Nicolas's welcome email, open the wiki and open
 * the monitoring dashboard. Set when the game starts; each task is crossed out the first time the
 * player does it (any computer counts), tracked through UInvestigationStateSubsystem reads.
 *
 * Once every task is done, after IncidentDelaySeconds the legacy01 incident starts (Incident.Legacy01.Start,
 * which brings legacy01 onto the monitoring dashboard as Unreachable) and the HUD switches to the
 * "legacy01 unreachable" objective: find the credentials (read Dan_Legacy01Access anywhere), open the server
 * room terminal (App/Terminal, marked by UTerminalScreenWidgetBase) and connect to legacy01
 * (Incident.Legacy01.Connected, which also crosses out the first two).
 *
 * Every task carries a hint. In hardcore mode (UObjectiveSubsystem::IsHardcore) the HUD hides the hints and the
 * incident objective is only "Fix the issue", with no steps.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UFirstShiftObjective : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FName WelcomeMailId;
	static const FName WikiAppId;
	static const FName MonitoringAppId;
	static const FName CredentialsMailId;
	/** App/Terminal is marked read when the player opens the server room terminal. */
	static const FName TerminalAppId;
	static const FName IncidentStartTag;
	static const FName ConnectedTag;
	static const FName FindCredentialsTaskId;
	static const FName OpenTerminalTaskId;
	static const FName AccessLegacy01TaskId;

	/** Seconds between finishing the first shift and the incident, so the player sees the last task crossed out. */
	static constexpr float IncidentDelaySeconds = 3.f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void BeginShift();
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId);
	void StartLegacy01Incident();
	void ShowIncidentObjective();
	void CrossOutIncidentTasks();
	void HandleTagAdded(FGameplayTag Tag);
	void HandleHardcoreChanged();

	FDelegateHandle ContentReadHandle;
	FDelegateHandle TagAddedHandle;
	FDelegateHandle ResetHandle;
	FDelegateHandle HardcoreHandle;
	FTimerHandle IncidentTimer;
	bool bIncidentScheduled = false;
	/** The legacy01 incident objective is on the HUD (until the story takes over). */
	bool bIncidentShown = false;
};
