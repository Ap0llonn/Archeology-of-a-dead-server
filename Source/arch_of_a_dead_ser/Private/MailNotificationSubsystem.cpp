#include "MailNotificationSubsystem.h"

#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UMailNotificationSubsystem::NotifyMailArrived(FGameplayTag ArrivalTag, USoundBase* Sound)
{
	if (ClaimArrival(ArrivalTag) && Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

bool UMailNotificationSubsystem::ClaimArrival(FGameplayTag ArrivalTag)
{
	if (!ArrivalTag.IsValid() || NotifiedArrivals.HasTagExact(ArrivalTag))
	{
		return false;
	}
	NotifiedArrivals.AddTag(ArrivalTag);
	return true;
}
