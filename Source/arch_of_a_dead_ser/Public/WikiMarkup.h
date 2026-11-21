#pragma once

#include "CoreMinimal.h"
#include "Components/RichTextBlockDecorator.h"
#include "WikiMarkup.generated.h"

class UDataTable;

/** Wiki body markup rules shared by the renderer fallback and the content validator. */
namespace WikiMarkup
{
	/** "link" or a row in the rich text style table. */
	ARCH_OF_A_DEAD_SER_API bool IsKnownTag(const FString& TagName, const UDataTable* StyleSet);

	/** Authoring problems: unknown or nested tags, unclosed or stray closers, links without a quoted id. */
	ARCH_OF_A_DEAD_SER_API TArray<FString> Validate(const FString& Body, const UDataTable* StyleSet);
}

/** Renders runs with an unknown tag as plain text (the engine would otherwise show the raw markup). */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UWikiFallbackDecorator : public URichTextBlockDecorator
{
	GENERATED_BODY()

public:
	UWikiFallbackDecorator(const FObjectInitializer& ObjectInitializer);

	virtual TSharedPtr<ITextDecorator> CreateDecorator(URichTextBlock* InOwner) override;
};
