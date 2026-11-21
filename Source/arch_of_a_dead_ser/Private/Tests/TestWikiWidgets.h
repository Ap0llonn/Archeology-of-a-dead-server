#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "WikiLinkHandler.h"
#include "TestWikiWidgets.generated.h"

/** Automation-test link handler: remembers the last page it was asked to open. */
UCLASS(NotBlueprintable, HideDropdown)
class UTestWikiLinkHandler : public UObject, public IWikiLinkHandler
{
	GENERATED_BODY()

public:
	FName LastPageId;

	virtual void HandleWikiLink_Implementation(FName PageId) override { LastPageId = PageId; }
};
