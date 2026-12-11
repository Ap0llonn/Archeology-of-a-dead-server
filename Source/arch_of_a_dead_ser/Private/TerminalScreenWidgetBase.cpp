#include "TerminalScreenWidgetBase.h"

#include "Components/EditableText.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "ContentTypes.h"
#include "Engine/Font.h"
#include "InvestigationStateSubsystem.h"
#include "TerminalNotebookEntryWidget.h"
#include "TerminalOsComponent.h"
#include "UObject/ConstructorHelpers.h"

void FTerminalTypingAnimation::Start(const FString& InText, float InCharsPerSecond)
{
	Text = InText;
	CharsPerSecond = FMath::Max(InCharsPerSecond, 0.f);
	Elapsed = 0.f;
	VisibleCount = 0;
	bActive = !Text.IsEmpty();
}

bool FTerminalTypingAnimation::Tick(float Dt)
{
	if (!bActive)
	{
		return true;
	}
	Elapsed += FMath::Max(Dt, 0.f);
	VisibleCount = FMath::Clamp(FMath::FloorToInt(Elapsed * CharsPerSecond), 0, Text.Len());
	if (VisibleCount >= Text.Len())
	{
		bActive = false;
	}
	return !bActive;
}

void FTerminalTypingAnimation::Skip()
{
	VisibleCount = Text.Len();
	bActive = false;
}

FString FTerminalTypingAnimation::Visible() const
{
	return Text.Left(VisibleCount);
}

UTerminalScreenWidgetBase::UTerminalScreenWidgetBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static ConstructorHelpers::FObjectFinder<UFont> MonoFont(TEXT("/Engine/EngineFonts/DroidSansMono"));
	if (MonoFont.Succeeded())
	{
		ConsoleFont = FSlateFontInfo(MonoFont.Object, 14);
	}
}

void UTerminalScreenWidgetBase::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (InputBox)
	{
		InputBox->OnTextCommitted.AddUniqueDynamic(this, &UTerminalScreenWidgetBase::HandleInputCommitted);
	}
}

void UTerminalScreenWidgetBase::NativeDestruct()
{
	Unbind();
	Super::NativeDestruct();
}

void UTerminalScreenWidgetBase::Unbind()
{
	if (UTerminalOsComponent* Terminal = BoundTerminal.Get())
	{
		Terminal->OnTranscriptChangedNative.Remove(TranscriptHandle);
		Terminal->OnNotebookChangedNative.Remove(NotebookHandle);
	}
	TranscriptHandle.Reset();
	NotebookHandle.Reset();
	BoundTerminal.Reset();
}

void UTerminalScreenWidgetBase::BindTerminal(UTerminalOsComponent* Terminal)
{
	Unbind();
	Typing = FTerminalTypingAnimation();
	if (InputBox)
	{
		InputBox->SetIsReadOnly(false);
	}
	BoundTerminal = Terminal;
	if (Terminal)
	{
		TranscriptHandle = Terminal->OnTranscriptChangedNative.AddUObject(this, &UTerminalScreenWidgetBase::OnTranscriptChanged);
		NotebookHandle = Terminal->OnNotebookChangedNative.AddUObject(this, &UTerminalScreenWidgetBase::OnNotebookChanged);
	}
	RebuildTranscript();
	RebuildNotebook();
	RefreshPrompt();
	FocusInput();
	MarkOpenedByPlayer();
}

void UTerminalScreenWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();
	MarkOpenedByPlayer();
}

void UTerminalScreenWidgetBase::MarkOpenedByPlayer()
{
	// Only the full-screen copy counts: a copy drawn on a monitor in the world is not in the viewport.
	if (!BoundTerminal.IsValid() || !IsInViewport())
	{
		return;
	}
	if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
	{
		State->MarkContentRead(ContentTypes::App, OpenedAppId, FGameplayTag());
	}
}

void UTerminalScreenWidgetBase::OnTranscriptChanged()
{
	RebuildTranscript();
	RefreshPrompt();
	// Password state changes with the transcript, and it enables/disables the notebook entries.
	RebuildNotebook();
}

void UTerminalScreenWidgetBase::OnNotebookChanged()
{
	RebuildNotebook();
}

void UTerminalScreenWidgetBase::RebuildTranscript()
{
	if (!TranscriptBox)
	{
		return;
	}
	TranscriptBox->ClearChildren();
	if (const UTerminalOsComponent* Terminal = BoundTerminal.Get())
	{
		for (const FTerminalLine& Line : Terminal->GetTranscript())
		{
			UTextBlock* Block = NewObject<UTextBlock>(this);
			Block->SetText(Line.Text);
			Block->SetFont(ConsoleFont);
			Block->SetAutoWrapText(true);
			FLinearColor Color = TextColor;
			if (Line.Kind == ETerminalLineKind::System)
			{
				Color = MutedColor;
			}
			else if (Line.Kind == ETerminalLineKind::Error)
			{
				Color = ErrorColor;
			}
			else if (Line.Kind == ETerminalLineKind::Broadcast)
			{
				Color = NewAccentColor;
			}
			Block->SetColorAndOpacity(FSlateColor(Color));
			TranscriptBox->AddChild(Block);
		}
	}
	TranscriptBox->ScrollToEnd();
	bScrollPending = true; // layout is not updated yet, scroll again next tick
}

void UTerminalScreenWidgetBase::RebuildNotebook()
{
	if (!NotebookList)
	{
		return;
	}
	NotebookList->ClearChildren();
	const UTerminalOsComponent* Terminal = BoundTerminal.Get();
	if (!Terminal || !EntryClass)
	{
		return;
	}
	const bool bPassword = Terminal->IsAwaitingPassword();
	FText LastLabel;
	bool bFirst = true;
	for (const FTerminalNotebookEntry& Entry : Terminal->GetNotebook())
	{
		if (bFirst || !Entry.SourceLabel.EqualTo(LastLabel))
		{
			UTextBlock* Header = NewObject<UTextBlock>(this);
			Header->SetText(Entry.SourceLabel);
			Header->SetFont(ConsoleFont);
			Header->SetColorAndOpacity(FSlateColor(MutedColor));
			NotebookList->AddChild(Header);
			LastLabel = Entry.SourceLabel;
			bFirst = false;
		}
		if (UTerminalNotebookEntryWidget* Widget = CreateWidget<UTerminalNotebookEntryWidget>(this, EntryClass))
		{
			Widget->SetEntry(Entry, this, bPassword);
			NotebookList->AddChild(Widget);
		}
	}
}

void UTerminalScreenWidgetBase::RefreshPrompt()
{
	const UTerminalOsComponent* Terminal = BoundTerminal.Get();
	if (PromptLabel)
	{
		PromptLabel->SetText(FText::FromString(Terminal ? Terminal->GetPrompt() : FString()));
		PromptLabel->SetFont(ConsoleFont);
		PromptLabel->SetColorAndOpacity(FSlateColor(TextColor));
	}
	if (InputBox)
	{
		InputBox->SetIsPassword(Terminal && Terminal->IsAwaitingPassword());
		InputBox->SetFont(ConsoleFont);
	}
}

void UTerminalScreenWidgetBase::FocusInput()
{
	if (InputBox)
	{
		InputBox->SetKeyboardFocus();
	}
}

void UTerminalScreenWidgetBase::HandleInputCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod != ETextCommit::OnEnter || Typing.IsActive())
	{
		return;
	}
	if (UTerminalOsComponent* Terminal = BoundTerminal.Get())
	{
		if (UInvestigationStateSubsystem* State = UInvestigationStateSubsystem::Get(this))
		{
			// Typing into the terminal means the player has it open.
			State->MarkContentRead(ContentTypes::App, OpenedAppId, FGameplayTag());
		}
		const FString Raw = Text.ToString();
		InputBox->SetText(FText::GetEmpty());
		Terminal->SubmitInput(Raw);
	}
	FocusInput();
}

void UTerminalScreenWidgetBase::PlayNotebookEntry(FName CommandId)
{
	UTerminalOsComponent* Terminal = BoundTerminal.Get();
	if (!Terminal || !InputBox || Typing.IsActive() || Terminal->IsAwaitingPassword())
	{
		return;
	}
	for (const FTerminalNotebookEntry& Entry : Terminal->GetNotebook())
	{
		if (Entry.CommandId == CommandId)
		{
			InputBox->SetText(FText::GetEmpty());
			Typing.Start(Entry.Command, 40.f);
			InputBox->SetIsReadOnly(Typing.IsActive());
			return;
		}
	}
}

void UTerminalScreenWidgetBase::FinishTyping()
{
	const FString Command = Typing.GetFullText();
	Typing.Skip();
	if (InputBox)
	{
		InputBox->SetText(FText::FromString(Command));
		InputBox->SetIsReadOnly(false);
	}
	if (UTerminalOsComponent* Terminal = BoundTerminal.Get())
	{
		if (InputBox)
		{
			InputBox->SetText(FText::GetEmpty());
		}
		Terminal->SubmitInput(Command);
	}
	FocusInput();
}

void UTerminalScreenWidgetBase::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bScrollPending && TranscriptBox)
	{
		TranscriptBox->ScrollToEnd();
		bScrollPending = false;
	}
	if (Typing.IsActive())
	{
		const bool bDone = Typing.Tick(InDeltaTime);
		if (bDone)
		{
			FinishTyping();
		}
		else if (InputBox)
		{
			InputBox->SetText(FText::FromString(Typing.Visible()));
		}
	}
}

FReply UTerminalScreenWidgetBase::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (Typing.IsActive() && !InKeyEvent.GetKey().IsModifierKey())
	{
		FinishTyping();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UTerminalScreenWidgetBase::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (Typing.IsActive() && !InKeyEvent.GetKey().IsModifierKey())
	{
		FinishTyping();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UTerminalScreenWidgetBase::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Typing.IsActive())
	{
		FinishTyping();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UTerminalScreenWidgetBase::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (Typing.IsActive())
	{
		FinishTyping();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
