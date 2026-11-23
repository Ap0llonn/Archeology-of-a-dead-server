#include "WikiLinkDecorator.h"

#include "Components/RichTextBlock.h"
#include "Framework/Text/SlateHyperlinkRun.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "WikiLinkHandler.h"

bool WikiLink::ParseLink(const TMap<FString, FString>& MetaData, FName& OutPageId)
{
	const FString* Id = MetaData.Find(TEXT("id"));
	if (!Id || Id->TrimStartAndEnd().IsEmpty())
	{
		return false;
	}
	OutPageId = FName(*Id->TrimStartAndEnd());
	return true;
}

bool WikiLink::Dispatch(UObject* From, FName PageId)
{
	for (UObject* Object = From; Object; Object = Object->GetOuter())
	{
		if (Object->GetClass()->ImplementsInterface(UWikiLinkHandler::StaticClass()))
		{
			IWikiLinkHandler::Execute_HandleWikiLink(Object, PageId);
			return true;
		}
	}
	return false;
}

namespace
{
	class FWikiLinkRichTextDecorator : public FRichTextDecorator
	{
	public:
		FWikiLinkRichTextDecorator(URichTextBlock* InOwner, const FSlateColor& InLinkColor)
			: FRichTextDecorator(InOwner)
			, WeakOwner(InOwner)
			, LinkColor(InLinkColor)
		{
			ButtonStyle.SetNormal(FSlateNoResource());
			ButtonStyle.SetHovered(FSlateNoResource());
			ButtonStyle.SetPressed(FSlateNoResource());
			ButtonStyle.SetNormalPadding(FMargin(0));
			ButtonStyle.SetPressedPadding(FMargin(0));
		}

		virtual bool Supports(const FTextRunParseResults& RunParseResult, const FString& Text) const override
		{
			return RunParseResult.Name == TEXT("link");
		}

	protected:
		virtual TSharedPtr<SWidget> CreateDecoratorWidget(const FTextRunInfo& RunInfo, const FTextBlockStyle& DefaultTextStyle) const override
		{
			FName PageId;
			if (!WikiLink::ParseLink(RunInfo.MetaData, PageId))
			{
				// Malformed link: readable plain label, not clickable.
				return SNew(STextBlock).Text(RunInfo.Content).TextStyle(&DefaultTextStyle);
			}

			FTextBlockStyle LinkStyle = DefaultTextStyle;
			LinkStyle.SetColorAndOpacity(LinkColor);
			LinkStyle.SetUnderlineBrush(FCoreStyle::Get().GetWidgetStyle<FHyperlinkStyle>("Hyperlink").TextStyle.UnderlineBrush);

			TWeakObjectPtr<URichTextBlock> Owner = WeakOwner;
			return SNew(SButton)
				.ButtonStyle(&ButtonStyle)
				.ContentPadding(FMargin(0))
				.Cursor(EMouseCursor::Hand)
				.IsFocusable(false)
				.OnClicked_Lambda([Owner, PageId]()
				{
					WikiLink::Dispatch(Owner.Get(), PageId);
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(RunInfo.Content).TextStyle(&LinkStyle)
				];
		}

	private:
		TWeakObjectPtr<URichTextBlock> WeakOwner;
		FSlateColor LinkColor;
		FButtonStyle ButtonStyle;
	};
}

UWikiLinkDecorator::UWikiLinkDecorator(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, LinkColor(FLinearColor(0.0018f, 0.0595f, 0.4179f))
{
}

TSharedPtr<ITextDecorator> UWikiLinkDecorator::CreateDecorator(URichTextBlock* InOwner)
{
	return MakeShared<FWikiLinkRichTextDecorator>(InOwner, LinkColor);
}
