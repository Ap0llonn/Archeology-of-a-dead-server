#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FirstShiftObjective.generated.h"

/**
 * The game's first objective, "First shift": read Nicolas's welcome email, open the wiki and open
 * the monitoring dashboard. Set when the game starts; each task is crossed out the first time the
 * player does it (any computer counts), tracked through UInvestigationStateSubsystem reads.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UFirstShiftObjective : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static const FName WelcomeMailId;
	static const FName WikiAppId;
	static const FName MonitoringAppId;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	void HandleContentRead(FName ContentType, FName ContentId, FGameplayTag ComputerId);

	FDelegateHandle ContentReadHandle;
};
