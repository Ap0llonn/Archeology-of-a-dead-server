#include "WikiMarkup.h"

#include "Components/RichTextBlock.h"
#include "Engine/DataTable.h"
#include "Internationalization/Regex.h"

bool WikiMarkup::IsKnownTag(const FString& TagName, const UDataTable* StyleSet)
{
	if (TagName == TEXT("link"))
	{
		return true;
	}
	return StyleSet && StyleSet->FindRow<FRichTextStyleRow>(FName(*TagName), TEXT("WikiMarkup"), false) != nullptr;
}

TArray<FString> WikiMarkup::Validate(const FString& Body, const UDataTable* StyleSet)
{
	TArray<FString> Problems;
	int32 Depth = 0;
	FString OpenTag;
	for (int32 Index = 0; Index < Body.Len(); ++Index)
	{
		if (Body[Index] != TEXT('<'))
		{
			continue;
		}
		const int32 Close = Body.Find(TEXT(">"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Index);
		if (Close == INDEX_NONE)
		{
			Problems.Add(FString::Printf(TEXT("'<' at %d is never closed with '>'"), Index));
			break;
		}
		const FString Inside = Body.Mid(Index + 1, Close - Index - 1);
		Index = Close;
		if (Inside == TEXT("/"))
		{
			if (Depth == 0)
			{
				Problems.Add(TEXT("stray closing tag '</>'"));
			}
			Depth = FMath::Max(0, Depth - 1);
			continue;
		}

		FString Name, Attributes;
		if (!Inside.Split(TEXT(" "), &Name, &Attributes))
		{
			Name = Inside;
		}
		if (Depth > 0)
		{
			Problems.Add(FString::Printf(TEXT("tag <%s> is nested inside <%s>; nesting isn't supported"), *Name, *OpenTag));
		}
		if (!IsKnownTag(Name, StyleSet))
		{
			Problems.Add(FString::Printf(TEXT("unknown tag <%s>"), *Name));
		}
		if (Name == TEXT("link"))
		{
			const FRegexPattern IdPattern(TEXT("^id=\"[^\"]+\"$"));
			FRegexMatcher Matcher(IdPattern, Attributes.TrimStartAndEnd());
			if (!Matcher.FindNext())
			{
				Problems.Add(TEXT("<link> needs id=\"PageId\" with the id in quotes"));
			}
		}
		OpenTag = Name;
		++Depth;
	}
	if (Depth > 0)
	{
		Problems.Add(FString::Printf(TEXT("tag <%s> is never closed with '</>'"), *OpenTag));
	}
	return Problems;
}

namespace
{
	class FWikiFallbackRichTextDecorator : public FRichTextDecorator
	{
	public:
		explicit FWikiFallbackRichTextDecorator(URichTextBlock* InOwner)
			: FRichTextDecorator(InOwner)
		{
		}

		virtual bool Supports(const FTextRunParseResults& RunParseResult, const FString& Text) const override
		{
			// Claim only tags nothing else understands; the base Create() then emits the content in the default style.
			return !RunParseResult.Name.IsEmpty() && !WikiMarkup::IsKnownTag(RunParseResult.Name, Owner ? Owner->GetTextStyleSet() : nullptr);
		}
	};
}

UWikiFallbackDecorator::UWikiFallbackDecorator(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

TSharedPtr<ITextDecorator> UWikiFallbackDecorator::CreateDecorator(URichTextBlock* InOwner)
{
	return MakeShared<FWikiFallbackRichTextDecorator>(InOwner);
}
