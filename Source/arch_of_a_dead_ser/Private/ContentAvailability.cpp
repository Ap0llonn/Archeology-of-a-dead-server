#include "ContentAvailability.h"

bool FContentAvailability::IsAvailable(const FGameplayTag& ComputerId, const FGameplayTagContainer& ReachedTags) const
{
	if (ArrivalTag.IsValid() && !ReachedTags.HasTagExact(ArrivalTag))
	{
		return false;
	}
	return Scope == EContentScope::AllComputers || (ComputerId.IsValid() && ComputerIds.HasTagExact(ComputerId));
}
