#pragma once

#include "CoreMinimal.h"
#include "ContentAvailability.h"
#include "Engine/DataTable.h"
#include "WikiTypes.generated.h"

/** One page of the internal wiki. The row name is the PageId. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FWikiPage : public FTableRowBase
{
	GENERATED_BODY()

	FWikiPage()
	{
		Availability.Scope = EContentScope::AllComputers;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FText Title;

	/** Sidebar group. Empty pages are listed under "Uncategorized", last. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FText Category;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FText Author;

	/** Display only, e.g. "Last updated 8 years ago". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FText LastUpdated;

	/** Order within the category (ascending). Categories are ordered by their lowest SortOrder. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	int32 SortOrder = 0;

	/** Extra search terms, separated by spaces or commas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FText Keywords;

	/** Rich text markup: <h1>, <h2>, <cmd>, <muted>, <warn>, <link id="PageId">label</>. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki", meta = (MultiLine = true))
	FText Body;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FContentAvailability Availability;
};

USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FWikiPageListItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Wiki")
	FName PageId;

	UPROPERTY(BlueprintReadOnly, Category = "Wiki")
	FText Title;

	UPROPERTY(BlueprintReadOnly, Category = "Wiki")
	FText Category;
};
