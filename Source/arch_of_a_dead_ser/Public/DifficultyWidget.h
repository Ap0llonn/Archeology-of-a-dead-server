#pragma once

#include "CoreMinimal.h"
#include "GameOverWidget.h"
#include "DifficultyWidget.generated.h"

class UButton;

/**
 * Difficulty choice shown by the main menu's New Game button: Normal (hints under the next objective step) or
 * Hardcore (no hints; after the first shift the objective only says "Fix the issue"). Picking one saves it
 * (the same setting as Settings > Hardcore mode) and opens the office. Back and Esc return to the menu.
 * Same look as the pause and Settings screens.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API UDifficultyWidget : public UGameOverWidget
{
	GENERATED_BODY()

public:
	UDifficultyWidget(const FObjectInitializer& ObjectInitializer);

	/** Opens the difficulty screen over the main menu and gives it the keyboard, on the current setting. */
	UFUNCTION(BlueprintCallable, Category = "Difficulty Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "Open Difficulty Menu"))
	static UDifficultyWidget* OpenDifficultyMenu(UObject* WorldContextObject);

	/** Stores the choice in the player's settings and saves them. */
	static void ApplyDifficulty(bool bHardcore, bool bSave = true);

	/** The map New Game opens. */
	static const TCHAR* GameMap;

protected:
	virtual void BuildTree() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;

	UFUNCTION()
	void HandleNormal();

	UFUNCTION()
	void HandleHardcore();

	UFUNCTION()
	void HandleBack();

private:
	UPROPERTY(Transient)
	TObjectPtr<UButton> NormalButton;

	UPROPERTY(Transient)
	TObjectPtr<UButton> HardcoreButton;

	bool bStarting = false;

	void Start(bool bHardcore);
};
