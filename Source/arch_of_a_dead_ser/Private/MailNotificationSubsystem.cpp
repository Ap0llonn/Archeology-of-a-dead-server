#include "MailNotificationSubsystem.h"

#include "GameOverSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

void UMailNotificationSubsystem::NotifyMailArrived(FGameplayTag ArrivalTag, USoundBase* Sound)
{
	if (ClaimArrival(ArrivalTag) && Sound && !UGameOverSubsystem::IsPowerOut(this))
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

void UMailNotificationSubsystem::NotifyMailDelivered(FName MailId, USoundBase* Sound)
{
	if (ClaimDelivery(MailId) && Sound && !UGameOverSubsystem::IsPowerOut(this))
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

bool UMailNotificationSubsystem::ClaimDelivery(FName MailId)
{
	if (MailId.IsNone())
	{
		return false;
	}
	bool bAlreadyClaimed = false;
	NotifiedDeliveries.Add(MailId, &bAlreadyClaimed);
	return !bAlreadyClaimed;
}
