#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "WikiTypes.h"

class UDataTable;

/** Single source of truth for which wiki pages a computer can see, and in what order. */
namespace WikiIndex
{
	/** Sidebar list: categories by their lowest SortOrder (Uncategorized last), pages by SortOrder then Title. */
	ARCH_OF_A_DEAD_SER_API TArray<FWikiPageListItem> ListPages(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, FName ExcludePageId = NAME_None);

	/** Available pages whose Title or Keywords contain every query word (case-insensitive), sorted by Title. */
	ARCH_OF_A_DEAD_SER_API TArray<FWikiPageListItem> Search(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, const FString& Query);

	/** False when the page is missing or not available on this computer yet. */
	ARCH_OF_A_DEAD_SER_API bool FindAvailablePage(const UDataTable* Table, const FGameplayTag& ComputerId,
		const FGameplayTagContainer& ReachedTags, FName PageId, FWikiPage& OutPage);

	ARCH_OF_A_DEAD_SER_API FText UncategorizedLabel();
}
