#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "WikiLinkHandler.generated.h"

UINTERFACE(BlueprintType)
class ARCH_OF_A_DEAD_SER_API UWikiLinkHandler : public UInterface
{
	GENERATED_BODY()
};

/** Implemented by whatever owns a wiki rich-text body; receives clicks on <link id="..."> runs. */
class ARCH_OF_A_DEAD_SER_API IWikiLinkHandler
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Wiki")
	void HandleWikiLink(FName PageId);
};
