#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ContentAvailability.generated.h"

UENUM(BlueprintType)
enum class EContentScope : uint8
{
	/** Visible on every computer, including ones without a ComputerId. */
	AllComputers,
	/** Visible only on the listed computers. An empty list shows it nowhere (a draft). */
	ListedComputers
};

/** Who can see a piece of content (mail, wiki page, ...) and from when. Embedded in content rows. */
USTRUCT(BlueprintType)
struct ARCH_OF_A_DEAD_SER_API FContentAvailability
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content")
	EContentScope Scope = EContentScope::ListedComputers;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content", meta = (Categories = "Computer"))
	FGameplayTagContainer ComputerIds;

	/** Empty: present from the start. Otherwise appears once this investigation tag is reached. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Content", meta = (Categories = "Incident"))
	FGameplayTag ArrivalTag;

	bool IsAvailable(const FGameplayTag& ComputerId, const FGameplayTagContainer& ReachedTags) const;
};
