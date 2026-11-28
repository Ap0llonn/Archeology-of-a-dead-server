#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TerminalTypes.h"
#include "TerminalNotebookEntryWidget.generated.h"

class UButton;
class UTerminalScreenWidgetBase;
class UTextBlock;

/** One clickable command in the terminal notebook (WBP_TerminalNotebookEntry). */
UCLASS(Abstract, Blueprintable)
class ARCH_OF_A_DEAD_SER_API UTerminalNotebookEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Click calls Owner->PlayNotebookEntry. bDisabled greys the entry out (password prompt). */
	void SetEntry(const FTerminalNotebookEntry& InEntry, UTerminalScreenWidgetBase* InOwner, bool bDisabled = false);

protected:
	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UButton> EntryButton;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UTextBlock> CommandText;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UTextBlock> DescriptionText;

	UPROPERTY(BlueprintReadOnly, Category = "Terminal", meta = (BindWidget))
	TObjectPtr<UWidget> NewBadge;

	virtual void NativeOnInitialized() override;

private:
	UFUNCTION()
	void HandleClicked();

	FName CommandId = NAME_None;
	TWeakObjectPtr<UTerminalScreenWidgetBase> Owner;
};
