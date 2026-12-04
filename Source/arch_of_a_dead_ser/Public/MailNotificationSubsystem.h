#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "MailNotificationSubsystem.generated.h"

class USoundBase;

/** Plays the new-mail sound once per arrival, however many stations the mail lands on. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMailNotificationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Called by every station that got new mail from ArrivalTag; only the first call plays Sound. */
	void NotifyMailArrived(FGameplayTag ArrivalTag, USoundBase* Sound);

	/** True only the first time an arrival tag is claimed. */
	bool ClaimArrival(FGameplayTag ArrivalTag);

private:
	FGameplayTagContainer NotifiedArrivals;
};
