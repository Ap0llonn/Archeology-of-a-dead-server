#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "MailNotificationSubsystem.generated.h"

class USoundBase;

/**
 * Plays the new-mail sound once per arrival, however many stations the mail lands on.
 * An arrival is a reached tag (all its immediate mail at once) or one delayed mail delivery.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UMailNotificationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Called by every station that got new mail from ArrivalTag; only the first call plays Sound. */
	void NotifyMailArrived(FGameplayTag ArrivalTag, USoundBase* Sound);

	/** True only the first time an arrival tag is claimed. */
	bool ClaimArrival(FGameplayTag ArrivalTag);

	/** Called by every station a delayed mail was delivered to; only the first call plays Sound. */
	void NotifyMailDelivered(FName MailId, USoundBase* Sound);

	/** True only the first time a delivered mail is claimed. */
	bool ClaimDelivery(FName MailId);

private:
	FGameplayTagContainer NotifiedArrivals;
	TSet<FName> NotifiedDeliveries;
};
