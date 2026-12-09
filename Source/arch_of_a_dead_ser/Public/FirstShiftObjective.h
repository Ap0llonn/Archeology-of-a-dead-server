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
 * "legacy01 unreachable" objective, whose first task is to log in to legacy01 from a terminal. That task is
 * crossed out the first time Incident.Legacy01.Connected is reached.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UFirstShiftObjective : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FName WelcomeMailId;
	static const FName WikiAppId;
	static const FName MonitoringAppId;
	static const FName IncidentStartTag;
	static const FName ConnectedTag;
	static const FName AccessLegacy01TaskId;

	/** Seconds between finishing the first shift and the incident, so the player sees the last task crossed out. */
	static constexpr float IncidentDelaySeconds = 3.f;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void BeginShift();
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId);
	void StartLegacy01Incident();
	void HandleTagAdded(FGameplayTag Tag);

	FDelegateHandle ContentReadHandle;
	FDelegateHandle TagAddedHandle;
	FDelegateHandle ResetHandle;
	FTimerHandle IncidentTimer;
	bool bIncidentScheduled = false;
};
