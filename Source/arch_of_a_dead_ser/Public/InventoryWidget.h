#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "InventoryWidget.generated.h"

class UActorComponent;
class UImage;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

/** One carried item, read from a Blueprint ST_InventoryItem. */
struct FInventoryEntry
{
	FName Id;
	FText DisplayName;
	FText Description;
	FText TypeName;
	/** What is written on it, if it is a note. */
	FText Writing;
	TWeakObjectPtr<UObject> Icon;
};

/** A row in the inventory list that knows which item it stands for. */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UInventoryRowButton : public UButton
{
	GENERATED_BODY()

public:
	// Not focusable: the inventory screen keeps the keyboard.
	UInventoryRowButton() { InitIsFocusable(false); }

	int32 ItemIndex = INDEX_NONE;
	TDelegate<void(int32)> OnPicked;

	UFUNCTION()
	void HandleClicked() { OnPicked.ExecuteIfBound(ItemIndex); }
};

/**
 * The player's inventory, opened with Tab: item list on the left, the picked item's details on the right.
 * Reads the pawn's AC_Inventory when it opens. While it is up only the UI gets input, as on computers;
 * Tab or Esc closes it. Builds its own widget tree, in the style of UObjectiveHudWidget.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UInventoryWidget(const FObjectInitializer& ObjectInitializer);

	/** Opens the inventory of a pawn controlled by a local player. Does nothing if it is already open. */
	UFUNCTION(BlueprintCallable, Category = "Inventory", meta = (DefaultToSelf = "Pawn"))
	static UInventoryWidget* OpenInventory(APawn* Pawn);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void CloseInventory();

	/** The AC_Inventory on an actor, or null: the component with an "Inventory" array of structs. */
	static UActorComponent* FindInventory(const AActor* Owner);

	/** Reads every item out of an AC_Inventory component. */
	static TArray<FInventoryEntry> ReadItems(const UActorComponent* Inventory);

	void SetItems(TArray<FInventoryEntry> InItems);
	void SelectItem(int32 Index);
	int32 GetSelectedIndex() const { return SelectedIndex; }

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> PanelTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> BulletTexture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> LineTexture;

	UPROPERTY(Transient)
	TObjectPtr<UObject> Font;

	UPROPERTY(Transient)
	TObjectPtr<UObject> HandwritingFont;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	// Preview, so Tab closes the screen before Slate uses it to move focus.
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;

private:
	void BuildTree();
	UTextBlock* MakeText(FName Name, int32 Size, const FLinearColor& Color, int32 LetterSpacing = 0);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ItemList;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EmptyText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Details;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailIcon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailType;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailDescription;

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> DetailPaper;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailWriting;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryRowButton>> Rows;

	TArray<FInventoryEntry> Items;
	int32 SelectedIndex = INDEX_NONE;
};
