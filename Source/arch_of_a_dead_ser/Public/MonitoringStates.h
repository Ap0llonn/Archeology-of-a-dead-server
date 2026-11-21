#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MonitoringTypes.h"

class UDataTable;

namespace MonitoringStates
{
	/**
	 * The active state per server. A row is eligible when its ActivationTag is empty or reached; the highest
	 * StateOrder wins (ties: lower row name). Servers with no eligible row are omitted. Sorted by CardOrder, then ServerId.
	 */
	ARCH_OF_A_DEAD_SER_API TArray<FServerStateSelection> ResolveActiveStates(const UDataTable* Table,
		const FGameplayTagContainer& ReachedTags);
}
