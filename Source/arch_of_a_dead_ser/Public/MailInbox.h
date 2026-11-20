#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MailTypes.h"

class UDataTable;
class UInvestigationStateSubsystem;

/** Single source of truth for which mails a computer shows. */
namespace MailInbox
{
	/** Rows for ComputerId whose arrival tag (if any) is reached, newest SortOrder first, ties by row name. */
	ARCH_OF_A_DEAD_SER_API TArray<FMailListItem> Build(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, TFunctionRef<bool(FName MailId)> IsRead);

	/** Build using the investigation state's reached tags and per-computer read flags. Null State: no tags, all unread. */
	ARCH_OF_A_DEAD_SER_API TArray<FMailListItem> BuildFor(const UDataTable* Table, const FGameplayTag& ComputerId,
		const UInvestigationStateSubsystem* State);

	ARCH_OF_A_DEAD_SER_API int32 CountUnread(const TArray<FMailListItem>& Inbox);
}
