#pragma once

#include "CoreMinimal.h"
#include "GameOverWidget.h"
#include "SettingsWidget.generated.h"

class UButton;
class USlider;
class UTextBlock;
class UDeadServerUserSettings;

/**
 * Settings screen, from the main menu's Options button and the pause menu: mouse sensitivity, invert Y,
 * volumes, graphics quality, window mode and hardcore mode (no hints). Changes apply at once and are saved when the screen closes.
 * Same look as the pause and Game Over screens.
 */
UCLASS()
class ARCH_OF_A_DEAD_SER_API USettingsWidget : public UGameOverWidget
{
	GENERATED_BODY()

public:
	USettingsWidget(const FObjectInitializer& ObjectInitializer);

	/** Opens the Settings screen over whatever is showing and gives it the keyboard. */
	UFUNCTION(BlueprintCallable, Category = "Settings Menu", meta = (WorldContext = "WorldContextObject", DisplayName = "Open Settings Menu"))
	static USettingsWidget* OpenSettingsMenu(UObject* WorldContextObject);

	/** Saves and removes the screen. Back and Esc do this. */
	UFUNCTION(BlueprintCallable, Category = "Settings Menu")
	void Close();

	FSimpleDelegate OnClosed;

	/** "High", "Custom"... for an overall scalability level (-1 is custom). */
	static FText QualityName(int32 Level);

protected:
	virtual void BuildTree() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& KeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& MouseEvent) override;

	UFUNCTION()
	void HandleSensitivity(float Value);

	UFUNCTION()
	void HandleMasterVolume(float Value);

	UFUNCTION()
	void HandleMusicVolume(float Value);

	UFUNCTION()
	void HandleEffectsVolume(float Value);

	UFUNCTION()
	void HandleInvertY();

	UFUNCTION()
	void HandleHardcore();

	UFUNCTION()
	void HandleQualityDown();

	UFUNCTION()
	void HandleQualityUp();

	UFUNCTION()
	void HandleDisplayMode();

	UFUNCTION()
	void HandleBack();

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SensitivityText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InvertText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MasterText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MusicText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EffectsText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> QualityText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DisplayText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HardcoreText;

	bool bClosed = false;

	void Refresh();
	void SetQuality(int32 Level);

	UTextBlock* MakeText(const FText& Text, int32 Size, int32 Spacing, const FColor& Color);
	UButton* MakeButton(FName Name, const FText& Label, int32 Size);
	/** A label on the left and the control on the right, in the column. */
	void AddRow(const FText& Label, UWidget* Control);
	USlider* AddSlider(FName Name, const FText& Label, float Value, float Min, float Max, float Step, TObjectPtr<UTextBlock>& ValueText);
	/** "<  value  >": both arrows are returned so the caller can bind them. */
	void AddChoice(FName Name, const FText& Label, TObjectPtr<UTextBlock>& ValueText, UButton*& Previous, UButton*& Next);
};
