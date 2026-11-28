#include "TerminalNotebookEntryWidget.h"

#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "TerminalScreenWidgetBase.h"

void UTerminalNotebookEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (EntryButton)
	{
		EntryButton->OnClicked.AddUniqueDynamic(this, &UTerminalNotebookEntryWidget::HandleClicked);
	}
}

void UTerminalNotebookEntryWidget::SetEntry(const FTerminalNotebookEntry& InEntry, UTerminalScreenWidgetBase* InOwner, bool bDisabled)
{
	CommandId = InEntry.CommandId;
	Owner = InOwner;

	const FLinearColor Text = InOwner ? InOwner->TextColor : FLinearColor::White;
	const FLinearColor Muted = InOwner ? InOwner->MutedColor : FLinearColor::Gray;
	const FLinearColor Accent = InOwner ? InOwner->NewAccentColor : FLinearColor::Yellow;

	if (CommandText)
	{
		CommandText->SetText(FText::FromString(InEntry.Command));
		CommandText->SetColorAndOpacity(FSlateColor(Text));
		if (InOwner)
		{
			CommandText->SetFont(InOwner->ConsoleFont);
		}
	}
	if (DescriptionText)
	{
		DescriptionText->SetText(InEntry.Description);
		DescriptionText->SetColorAndOpacity(FSlateColor(Muted));
		if (InOwner)
		{
			DescriptionText->SetFont(InOwner->ConsoleFont);
		}
	}
	if (NewBadge)
	{
		NewBadge->SetVisibility(InEntry.bNew ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (UTextBlock* BadgeText = Cast<UTextBlock>(NewBadge))
		{
			BadgeText->SetColorAndOpacity(FSlateColor(Accent));
		}
		else if (UImage* BadgeImage = Cast<UImage>(NewBadge))
		{
			BadgeImage->SetColorAndOpacity(Accent);
		}
	}
	if (EntryButton)
	{
		EntryButton->SetIsEnabled(!bDisabled);
	}
}

void UTerminalNotebookEntryWidget::HandleClicked()
{
	if (UTerminalScreenWidgetBase* Screen = Owner.Get())
	{
		Screen->PlayNotebookEntry(CommandId);
	}
}
