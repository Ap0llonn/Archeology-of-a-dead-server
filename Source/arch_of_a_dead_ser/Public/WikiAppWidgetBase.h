#pragma once

#include "CoreMinimal.h"
#include "ApplicationWidgetBase.h"
#include "WikiLinkHandler.h"
#include "WikiAppWidgetBase.generated.h"

/** Base for the wiki window: routes rich-text link clicks to the bound UWikiApplication. */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UWikiAppWidgetBase : public UApplicationWidgetBase, public IWikiLinkHandler
{
	GENERATED_BODY()

public:
	UWikiAppWidgetBase(const FObjectInitializer& ObjectInitializer);

	virtual void HandleWikiLink_Implementation(FName PageId) override;
};
