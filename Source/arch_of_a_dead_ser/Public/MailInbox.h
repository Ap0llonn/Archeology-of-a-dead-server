#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MailTypes.h"

class UDataTable;
class UInvestigationStateSubsystem;

/** Single source of truth for which mails a computer shows. */
namespace MailInbox
{
	/**
	 * Rows available on ComputerId, newest SortOrder first, ties by row name.
	 * A delayed row (ArrivalDelay with an arrival tag) also needs IsDelivered.
	 */
	ARCH_OF_A_DEAD_SER_API TArray<FMailListItem> Build(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, TFunctionRef<bool(FName MailId)> IsRead,
		TFunctionRef<bool(FName MailId)> IsDelivered);

	/** Build with no delayed mail delivered yet. */
	ARCH_OF_A_DEAD_SER_API TArray<FMailListItem> Build(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, TFunctionRef<bool(FName MailId)> IsRead);

	/** Build using the investigation state's tags, deliveries and per-computer read flags. Null State: no tags, all unread. */
	ARCH_OF_A_DEAD_SER_API TArray<FMailListItem> BuildFor(const UDataTable* Table, const FGameplayTag& ComputerId,
		const UInvestigationStateSubsystem* State);

	ARCH_OF_A_DEAD_SER_API int32 CountUnread(const TArray<FMailListItem>& Inbox);
}
