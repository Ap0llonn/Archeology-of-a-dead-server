#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Fonts/SlateFontInfo.h"
#include "TerminalScreenWidgetBase.generated.h"

class UEditableText;
class UScrollBox;
class UTerminalNotebookEntryWidget;
class UTerminalOsComponent;
class UTextBlock;

/** Reveals a command one character at a time. Plain C++ so it can be tested without a world. */
struct ARCH_OF_A_DEAD_SER_API FTerminalTypingAnimation
{
	void Start(const FString& InText, float InCharsPerSecond = 40.f);

	/** Advances the animation. Returns true when finished. */
	bool Tick(float Dt);

	/** Shows the whole text and ends the animation. */
	void Skip();

	FString Visible() const;
	bool IsActive() const { return bActive; }
	const FString& GetFullText() const { return Text; }

private:
	FString Text;
	float CharsPerSecond = 40.f;
	float Elapsed = 0.f;
	int32 VisibleCount = 0;
	bool bActive = false;
};

/**
 * Base for WBP_TerminalScreen. Renders the transcript and notebook of a UTerminalOsComponent, takes typed input,
 * and types a clicked notebook command into the input box before running it.
 */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UTerminalScreenWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	UTerminalScreenWidgetBase(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal")
	TSubclassOf<UTerminalNotebookEntryWidget> EntryClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FSlateFontInfo ConsoleFont;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FLinearColor BackgroundColor = FLinearColor(0.008f, 0.009f, 0.010f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FLinearColor TextColor = FLinearColor(0.78f, 0.80f, 0.80f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FLinearColor MutedColor = FLinearColor(0.45f, 0.48f, 0.50f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FLinearColor ErrorColor = FLinearColor(0.85f, 0.30f, 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Terminal|Style")
	FLinearColor NewAccentColor = FLinearColor(0.95f, 0.60f, 0.15f);

	/** Subscribes to the terminal, rebuilds both panels and focuses the input box. */
	UFUNCTION(BlueprintCallable, Category = "Terminal")
	void BindTerminal(UTerminalOsComponent* Terminal);

	/** Types the notebook command into the input box and runs it. Ignored while a password is awaited or typing. */
	void PlayNotebookEntry(FName CommandId);

	bool IsTyping() const { return Typing.IsActive(); }

	/** Marked read (App/Terminal) once the player has the terminal open: it shows the "Open the server room terminal" step done. */
	static inline const FName OpenedAppId = TEXT("Terminal");

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UScrollBox> TranscriptBox;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UTextBlock> PromptLabel;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UEditableText> InputBox;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UScrollBox> NotebookList;

	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	UFUNCTION()
	void HandleInputCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	void Unbind();
	void OnTranscriptChanged();
	void OnNotebookChanged();
	void RebuildTranscript();
	void RebuildNotebook();
	void RefreshPrompt();
	void FinishTyping();
	void FocusInput();
	void MarkOpenedByPlayer();

	TWeakObjectPtr<UTerminalOsComponent> BoundTerminal;
	FDelegateHandle TranscriptHandle;
	FDelegateHandle NotebookHandle;
	FTerminalTypingAnimation Typing;
	bool bScrollPending = false;
};
