#pragma once

#include "CoreMinimal.h"
#include "Components/RichTextBlockDecorator.h"
#include "Styling/SlateColor.h"
#include "WikiLinkDecorator.generated.h"

namespace WikiLink
{
	/** Reads the page id from a <link id="..."> run's metadata. False when missing or blank. */
	ARCH_OF_A_DEAD_SER_API bool ParseLink(const TMap<FString, FString>& MetaData, FName& OutPageId);

	/** Sends PageId to the first object in From's outer chain implementing IWikiLinkHandler. */
	ARCH_OF_A_DEAD_SER_API bool Dispatch(UObject* From, FName PageId);
}

/** Renders <link id="PageId">label</> as a clickable, underlined label that opens the page. */
UCLASS(Blueprintable)
class ARCH_OF_A_DEAD_SER_API UWikiLinkDecorator : public URichTextBlockDecorator
{
	GENERATED_BODY()

public:
	UWikiLinkDecorator(const FObjectInitializer& ObjectInitializer);

	/** Link label color; the font follows the rich text block's default style. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wiki")
	FSlateColor LinkColor;

	virtual TSharedPtr<ITextDecorator> CreateDecorator(URichTextBlock* InOwner) override;
};
